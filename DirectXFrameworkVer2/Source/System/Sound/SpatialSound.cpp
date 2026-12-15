#include "SpatialSound.h"
#include "SceneManager.h"
#include "Transform.h"
#include "FirstPersonCamera.h"
#include "NavMesh/NavigationSystem.h"
#include "Physics/Physics.h"
#include "Physics/PhysicsQuery.h"
#include "DebugDraw.h"
#include <algorithm>
#include <cmath>

using namespace DirectX::SimpleMath;

/** @brief 音の遮蔽判定と、通行可能な床を使った回折経路の探索をまとめる */
namespace
{
	// このステージではドアの高さが約34。床面との誤交差を避けるため足音を少し持ち上げる。
	constexpr float TraceInterval = 0.10f;
	constexpr float FloorLift = 1.0f;
	constexpr float MaxTransmissionRange = 150.0f;
	constexpr float TransmissionGain = 0.60f;
	constexpr float TransmissionHz = 1500.0f;
	constexpr float BendFadeSeconds = 0.2f;
	constexpr float CornerHeight = 10.0f;
	constexpr float BendHz = 4000.0f;

	/**
	 * @brief 区間の手前で判定を止め、両端の本人や接地面を壁として数えない
	 * @param from 始点
	 * @param to 終点
	 * @param filter 音源と聴取者の除外条件
	 * @return 経路に障害物があればtrue
	 */
	bool Blocked(const Vector3& from, const Vector3& to, const PhysicsQueryFilter& filter)
	{
		const Vector3 segment = to - from;
		const float length = segment.Length();
		if (length < 0.1f) return false;
		return Physics::Raycast({ from, segment / length, length - 0.05f }, filter).isHit;
	}
	/**
	 * @brief 塞がれた区間の左右にある歩行面から、両端を見通せる最も近い迂回路を選ぶ
	 * @param from 音源側の端点
	 * @param to 耳側の端点
	 * @param filter 発生元とプレイヤーを除外する条件
	 * @param corner 採用した回折点
	 * @return 壁を通らずに両端を結べればtrue
	 */
	bool FindDetour(const Vector3& from, const Vector3& to, const PhysicsQueryFilter& filter, Vector3& corner)
	{
		Vector3 side = (to - from).Cross(Vector3::UnitY);
		if (side.LengthSquared() < 0.0001f) return false;
		side.Normalize();
		auto& nav = NavigationSystem::GetInstance();
		const Vector3 center = (from + to) * 0.5f - Vector3::UnitY * CornerHeight;
		float shortest = 0;
		// 閉じた扉の前で毎回広範囲を探索しないよう、左右それぞれ3点まで調べる。
		for (float offset : { 8.0f, -8.0f, 16.0f, -16.0f, 32.0f, -32.0f })
		{
			Vector3 point;
			dtPolyRef polygon = 0;
			if (!nav.FindNearestPoint(center + side * offset, point, polygon)) continue;
			point.y += CornerHeight;
			const float first = (from - point).Length();
			const float second = (point - to).Length();
			if (first < 0.1f || second < 0.1f || (shortest > 0 && first + second >= shortest)) continue;
			if (Blocked(from, point, filter) || Blocked(point, to, filter)) continue;
			corner = point;
			shortest = first + second;
		}
		return shortest > 0;
	}
}

SpatialSound::SpatialSound(const Vector3& position, std::string ownerUUID, float range, bool follow, float height)
	: mPosition(position + Vector3::UnitY * height), mOwnerUUID(std::move(ownerUUID)),
	mRange(range), mFollow(follow), mHeight(height)
{
}

/**
 * @details
 * - プレイヤーの子から主観カメラを探し、無ければ身体の向きを使う。
 * - 描画と同じ左手座標系の向きと位置を取得する。
 */
SoundListener SpatialSound::Listener()
{
	SoundListener listener;
	Scene* scene = SceneManager::GetInstance().GetCurrentScene();
	if (!scene) return listener;
	auto* player = scene->FindGameObjectWithTag(Tag::Player);
	if (!player || !player->GetTransform()) return listener;
	listener.player = player;
	Transform* pose = player->GetTransform();
	if (auto* camera = player->GetComponentInChildren<FirstPersonCamera>())
	{
		if (auto* cameraPose = camera->GetOwner()->GetTransform()) pose = cameraPose;
	}
	listener.position = pose->GetWorldPosition();
	const auto rotation = pose->GetWorldRotation();
	listener.front = Vector3::Transform(Vector3::UnitZ, rotation);
	listener.up = Vector3::Transform(Vector3::UnitY, rotation);
	return listener;
}

float SpatialSound::Falloff(float distance, float range)
{
	if (range <= 0) return 1.0f;
	return std::clamp(1.0f - distance / range, 0.0f, 1.0f);
}

/**
 * @details
 * - 各区間の長さを加算し、前後の方向の内積から曲がり具合を求める。
 * - 角ごとの倍率に全区間の距離減衰を一度だけ掛ける。
 */
float SpatialSound::BendGain(const Vector3& source, const Vector3& ear,
	const std::vector<Vector3>& corners, float range)
{
	if (corners.empty()) return 0;
	float distance = 0;
	float gain = 1;
	Vector3 previous = source;
	for (size_t i = 0; i < corners.size(); ++i)
	{
		const auto& next = i + 1 < corners.size() ? corners[i + 1] : ear;
		Vector3 incoming = corners[i] - previous;
		Vector3 outgoing = next - corners[i];
		distance += incoming.Length();
		if (incoming.LengthSquared() < 0.0001f || outgoing.LengthSquared() < 0.0001f) return 0;
		incoming.Normalize();
		outgoing.Normalize();
		// 直進なら等倍、直角なら約6割。緩い曲がり角で過度に減衰させない。
		gain *= 0.6f + 0.4f * std::clamp(incoming.Dot(outgoing), -1.0f, 1.0f);
		previous = corners[i];
	}
	return gain * Falloff(distance + (ear - previous).Length(), range);
}

/**
 * @details
 * - 音源と耳の両端を除外して遮蔽物を検出する。
 * - 歩行経路の候補を取り、耳から見通せる点まで短縮する。
 * - 塞がれた区間は別の曲がり角を探し、迂回できない場合は候補を破棄する。
 */
void SpatialSound::Trace(const SoundListener& listener, GameObject* owner)
{
	mCorners.clear();
	mDirect.cutoffHz = 0;
	PhysicsQueryFilter filter{};
	filter.ignoredRoot = listener.player;
	filter.ignoredSecondRoot = owner;
	const Vector3 ear = listener.position;
	const Vector3 start = mPosition + Vector3::UnitY * FloorLift;
	if (!Blocked(start, ear, filter)) return;
	mDirect.cutoffHz = TransmissionHz;

	// 通れない扉や未生成のナビメッシュでは迂回音を作らず、透過音だけを残す。
	auto& nav = NavigationSystem::GetInstance();
	if (!nav.IsReady()) return;
	std::vector<Vector3> path;
	const Vector3 body = listener.player->GetTransform()->GetWorldPosition();
	// 高い位置の環境音など、歩行面の近くにない音を経路探索へ渡さない。
	Vector3 projected;
	dtPolyRef polygon = 0;
	if (!nav.FindNearestPoint(mPosition - Vector3::UnitY * mHeight, projected, polygon)) return;
	if (!nav.FindPath(projected, body, path) || path.size() < 2) return;

	// 床の上をそのまま照射すると段差に当たるため、通路内の判定を腰の高さまで上げる。
	path.front() = start;
	path.back() = ear;
	for (size_t i = 1; i + 1 < path.size(); ++i) path[i].y += CornerHeight;

	// 耳から見通せる最も遠い点までまとめて飛ばす。扉が閉じた区間を貫通する経路は破棄する。
	bool usedDetour = false;
	size_t end = path.size() - 1;
	while (end > 0)
	{
		// 始点と耳の直線は既に塞がっている。最初の反復では同じ区間を逆向きに再検査しない。
		size_t next = end == path.size() - 1 ? 1 : 0;
		while (next < end && Blocked(path[end], path[next], filter)) ++next;
		if (next == end)
		{
			// 元の経路を短縮しても通れないときは、1経路につき一度だけ別の通り道を試す。
			next = end - 1;
			Vector3 corner;
			if (usedDetour || !FindDetour(path[next], path[end], filter, corner))
			{
				mCorners.clear();
				return;
			}
			usedDetour = true;
			mCorners.push_back(corner);
		}
		if (next > 0) mCorners.push_back(path[next]);
		end = next;
	}
	std::reverse(mCorners.begin(), mCorners.end());
}

/**
 * @details
 * - 短い足音の頭が欠けないよう、初回は計算した音量をそのまま使う。
 * - 途中で経路が消えたり戻ったりしたら、その時点の音量から補間し直す。
 */
void SpatialSound::UpdateBend(const Vector3& ear, float deltaTime, float limit)
{
	const bool available = !mCorners.empty();
	float target = 0;
	if (available)
	{
		mBend.origin = mCorners.back();
		mBend.cutoffHz = BendHz;
		target = (std::min)(limit, BendGain(mPosition, ear, mCorners, mRange));
	}
	if (!mInitialized)
	{
		mFadeTime = BendFadeSeconds;
		mInitialized = true;
	}
	else if (available != mHasBend)
	{
		mFadeStartGain = mBend.gain;
		mFadeTime = 0;
	}
	mHasBend = available;
	mFadeTime = std::clamp(mFadeTime + deltaTime, 0.0f, BendFadeSeconds);
	mBend.gain = (std::min)(limit, std::lerp(mFadeStartGain, target, mFadeTime / BendFadeSeconds));
	if (!available && mFadeTime >= BendFadeSeconds) mBend = {};
}

/**
 * @details
 * - 継続音の位置を更新し、範囲外の音は探索を省く。
 * - 遮蔽と回折経路を一定間隔で調べ、距離減衰と到来方向を毎フレーム更新する。
 */
void SpatialSound::Update(const SoundListener& listener, float deltaTime)
{
	if (!listener.player)
	{
		mDirect = {};
		mBend = {};
		mInitialized = false;
		mCorners.clear();
		mRemaining = 0;
		return;
	}
	mRemaining -= deltaTime;
	auto* scene = SceneManager::GetInstance().GetCurrentScene();
	GameObject* owner = nullptr;
	if ((mFollow || mRemaining <= 0) && scene && !mOwnerUUID.empty())
		owner = scene->FindGameObjectByUUID(mOwnerUUID);
	if (mFollow && owner && owner->GetTransform())
	{
		mPosition = owner->GetTransform()->GetWorldPosition() + Vector3::UnitY * mHeight;
	}

	const float distance = (listener.position - mPosition).Length();
	if (mRange > 0 && distance >= mRange)
	{
		mDirect = {};
		mBend = {};
		mInitialized = false;
		mCorners.clear();
		mRemaining = 0;
		return;
	}
	if (mRemaining <= 0)
	{
		Trace(listener, owner);
		mRemaining = TraceInterval;
	}
	mDirect.origin = mPosition;
	const float clearGain = Falloff(distance, mRange);
	mDirect.gain = clearGain;
	if (mDirect.cutoffHz > 0)
	{
		// 壁越しでも距離減衰は一度だけ掛け、短距離の効果音は元の可聴距離を守る。
		const float limit = mRange > 0 ? (std::min)(mRange, MaxTransmissionRange) : MaxTransmissionRange;
		mDirect.gain = TransmissionGain * Falloff(distance, limit);
		UpdateBend(listener.position, deltaTime, clearGain - mDirect.gain);
	}
	else
	{
		// 見通しが戻った瞬間に角からの音を切らず、残った音量を徐々に直接音へ移す。
		UpdateBend(listener.position, deltaTime, clearGain);
		mDirect.gain = clearGain - mBend.gain;
	}
#ifdef _DEBUG
	DebugDraw::ScopedCategory category(DebugDrawCategory::Sound);
	const Vector3 color = mDirect.cutoffHz > 0 ? Vector3(1, 0.25f, 0.1f) : Vector3(0.2f, 1, 0.3f);
	DebugDraw::AddLine({ mPosition, listener.position, color });
	if (mBend.gain > 0 && !mCorners.empty())
	{
		Vector3 previous = mPosition;
		for (const auto& corner : mCorners)
		{
			DebugDraw::AddLine({ previous, corner, Vector3(0, 0.85f, 1) });
			previous = corner;
		}
		DebugDraw::AddLine({ previous, listener.position, Vector3(0, 0.85f, 1) });
	}
#endif
}
