#include "WeaponHitbox.h"
#include "BoxCollider.h"
#include "CapsuleCollider.h"
#include "Physics/CollisionMath.h"
#include "DebugDraw.h"
#include "GameObject.h"
#include "SkeletalMeshRenderer.h"
#include "imgui.h"
#include <algorithm>
#include <cmath>
#include <iostream>

using DirectX::SimpleMath::Matrix;
using DirectX::SimpleMath::Vector3;

namespace
{
	bool IsInRange(const PosedClipTime& track)
	{
		return !track.isLooping && track.hitboxRange &&
			track.hitboxRange->start <= track.clipTime && track.clipTime < track.hitboxRange->end;
	}
}

/** @brief 描画した刃に合わせる骨と両端、ワールド単位の太さを登録する
 * @param owner 武器と同じ骨格を持つ所有者
 * @param updateOrder コンポーネントの更新順
 */
WeaponHitbox::WeaponHitbox(GameObject* owner, int updateOrder) : Component(owner, updateOrder)
{
	RegisterStringProperty("BoneName", "鉈の骨", mBoneName);
	RegisterVector3Property("LocalBase", "刃元（骨からの位置）", mLocalBase);
	RegisterVector3Property("LocalTip", "刃先（骨からの位置）", mLocalTip);
	RegisterFloatProperty("Radius", "半径（ワールド）", mRadius, 0.01f);
}

const SkeletalMeshRenderer* WeaponHitbox::FindRenderer() const
{
	const auto* skin = mOwner->GetComponent<SkeletalMeshRenderer>();
	if (!skin || !skin->IsEnabled()) return nullptr;
	return skin;
}

/** @brief 描画時と同じ体の配置で刃のカプセルを組み立てる
 * @param skin 評価済みの骨格
 * @param blade ワールド空間の刃元と刃先の格納先
 * @return 骨の姿勢を取得できたか
 */
bool WeaponHitbox::TryReadBlade(const SkeletalMeshRenderer& skin, WeaponSweep::Blade& blade) const
{
	Matrix bone;
	if (!skin.TryGetPosedNodeWorldMatrix(mBoneName, bone)) return false;
	blade = WeaponSweep::ToWorld(mLocalBase, mLocalTip, bone);
	return true;
}

/** @brief 鉈を描いた時点の体の配置で、遮蔽を調べる胸の位置を求める
 * @details
 * - 使用中の骨格に描画済みの姿勢があるかを確認する
 * - その姿勢の行列で胸の高さをワールド座標へ移す
 * @param modelHeight Wardenのモデル空間での胸の高さ
 * @param chest 描画姿勢に対応するワールド座標
 * @return 有効な描画姿勢があるか
 */
bool WeaponHitbox::TryGetPosedChest(float modelHeight, Vector3& chest) const
{
	const auto* skin = FindRenderer();
	if (!IsEnabled() || !skin || skin->GetPoseRecord().serial == 0) return false;
	// 描画後に所有者が動いても、接触点と光線の始点は同じ姿勢の座標系を使う。
	chest = Vector3::Transform(Vector3(0, modelHeight, 0), skin->GetPoseRecord().modelToWorld);
	return true;
}

/** @brief 新しい振りで、攻撃に入る前に描画済みだった鉈を比較元にしない
 * @details
 * - 現在見えている姿勢の番号を消費済みにする
 * - 補間元、表示する標本、振り単位の警告を破棄する
 */
void WeaponHitbox::ResetSwingSample()
{
	const auto* skin = FindRenderer();
	mLastSerial = 0;
	if (skin) mLastSerial = skin->GetPoseRecord().serial;
	mPreviousSample.reset();
	mChecked.count = 0;
	mWarnedLimit = false;
	mWarnedShape = false;
	mWarnedBone = false;
	mWarnedRange = false;
}

/** @brief スキニング骨を間違えたとき、フレームごとに同じ警告を出し続けない */
void WeaponHitbox::WarnMissingBone()
{
	if (mWarnedBone) return;
	std::cerr << "WeaponHitbox: missing bone " << mBoneName << '\n';
	mWarnedBone = true;
}

/**
 * @brief 新しい姿勢で攻撃区間に重なった標本だけを調べ、相手側の接触を時刻順に返す
 * @details
 * - 振りに属する現在トラックの同じ時刻と骨を読み、最初の姿勢は区間内の1点だけを使う
 * - 同じ振りが連続して進んだときだけ補間し、シークをまたぐ架空の軌跡を作らない
 * - 指定された相手自身のカプセルまたは箱と重ね、後の標本での接触も残す
 * @param target 攻撃側が選んだ対象。空の場合も描画した姿勢の履歴を進める
 * @return 時刻順の接触候補
 */
std::vector<WeaponHitResult> WeaponHitbox::SweepAgainst(GameObject* target)
{
	std::vector<WeaponHitResult> contacts;
	const auto* skin = FindRenderer();
	if (!IsEnabled() || !skin || skin->GetPoseRecord().serial == 0)
	{
		mPreviousSample.reset();
		mChecked.count = 0;
		return contacts;
	}
	const auto& pose = skin->GetPoseRecord();
	// 更新が複数回来ても、同じ描画結果で区間を二度調べない。
	if (pose.serial == mLastSerial) return contacts;
	mLastSerial = pose.serial;
	mChecked.count = 0;
	const auto& track = pose.currentClipTime;
	WeaponSweep::Blade blade;
	if (!TryReadBlade(*skin, blade))
	{
		WarnMissingBone();
		mPreviousSample.reset();
		return contacts;
	}
	if (!track || track->isLooping || !track->hitboxRange)
	{
		// 攻撃中に使える区間が無い場合は空振りにし、設定を見直せるよう一振りで一度だけ知らせる。
		if (!mWarnedRange)
		{
			std::cerr << "WeaponHitbox: no usable Hitbox interval for this swing\n";
			mWarnedRange = true;
		}
		mPreviousSample.reset();
		return contacts;
	}
	if (!mPreviousSample || mPreviousSample->clipKey != track->clipKey)
	{
		// 振りの最初から区間内なら、別のクリップとの間を結ばず現在位置だけを調べる。
		if (IsInRange(*track))
		{
			mChecked.count = 1;
			mChecked.blades[0] = blade;
		}
	}
	else if (mPreviousSample->continuityId == pose.continuityId && mPreviousSample->time < track->clipTime)
	{
		mChecked = WeaponSweep::SampleInterval(mPreviousSample->blade, mPreviousSample->time, blade,
			track->clipTime, *track->hitboxRange, mRadius);
		if (mChecked.reachedLimit && !mWarnedLimit)
		{
			std::cerr << "WeaponHitbox: sample limit reached for " << mBoneName << '\n';
			mWarnedLimit = true;
		}
	}
	mPreviousSample = SwingSample{blade, track->clipKey, track->clipTime, pose.continuityId};
	mOverlaps.fill(false);
	if (!target || !target->IsActive() || mChecked.count == 0) return contacts;

	const auto* capsule = target->GetComponent<CapsuleCollider>();
	const auto* box = target->GetComponent<BoxCollider>();
	if (!capsule && !box && target->GetComponent<Collider>() && !mWarnedShape)
	{
		std::cerr << "WeaponHitbox: target collider shape is unsupported\n";
		mWarnedShape = true;
	}
	for (int i = 0; i < mChecked.count; ++i)
	{
		const auto& sample = mChecked.blades[i];
		const Physics::Capsule weapon{sample.base, sample.tip, mRadius};
		WeaponHitResult hit;
		// 対象をレイヤーで探し直すと同じレイヤーの壁を拾うため、指定された相手の現在の形だけと比較する。
		bool overlaps = capsule && capsule->IsEnabled() &&
			CollisionMath::CapsuleOverlapsCapsule(weapon, capsule->GetWorldCapsule(), hit.normal, hit.position);
		if (!overlaps && box && box->IsEnabled())
		{
			overlaps = CollisionMath::CapsuleOverlapsBox(weapon, box->GetWorldBox(), hit.normal, hit.position);
		}
		if (overlaps)
		{
			mOverlaps[i] = true;
			contacts.push_back(hit);
		}
	}
	return contacts;
}

/**
 * @brief 判定用の通し番号に触れず、描画した骨と時刻だけから表示を求める
 * @details
 * - 記録した骨の行列から、表示する刃元と刃先を求める
 * - 今のトラックの時刻を使い、区間内の表示にするか決める
 * @param blade 現在の姿勢での刃元と刃先
 * @param active 現在のトラックが有効区間内か
 * @return 表示に使える骨の姿勢があるか
 */
bool WeaponHitbox::TryGetDisplayBlade(WeaponSweep::Blade& blade, bool& active) const
{
	const auto* skin = FindRenderer();
	active = false;
	if (!IsEnabled() || !skin || !TryReadBlade(*skin, blade)) return false;
	const auto& track = skin->GetPoseRecord().currentClipTime;
	active = track && IsInRange(*track);
	return true;
}

/**
 * @brief 通常更新のないEdit・Pauseでも現在の刃を表示し、攻撃中は直前に調べた位置も色分けする
 * @details
 * - 描画済みの骨とクリップ秒だけを読み、表示のために判定履歴を進めない
 * - 同じ振りの直近の標本だけを、当たった位置は緑、有効な位置は赤で重ねる
 * @param renderer 現在のビュー
 */
void WeaponHitbox::DrawDebug(Renderer* renderer)
{
	WeaponSweep::Blade blade;
	bool active = false;
	if (!renderer || !TryGetDisplayBlade(blade, active)) return;
	const auto& pose = FindRenderer()->GetPoseRecord();
	// 刃や火花の上でもプレビューの輪郭を追いやすくし、区間内は純赤で区別する。
	constexpr Vector3 InactiveColor(1.0f, 0.30f, 0.32f);
	constexpr Vector3 ActiveColor(1.0f, 0.0f, 0.0f);
	constexpr Vector3 ContactColor(0.0f, 1.0f, 0.0f);
	const Vector3 color = active ? ActiveColor : InactiveColor;
	DebugDraw::AddCapsule(blade.base, blade.tip, mRadius, color);
	if (!mPreviousSample || mPreviousSample->continuityId != pose.continuityId || pose.serial - mLastSerial > 1) return;
	for (int i = 0; i < mChecked.count; ++i)
	{
		const auto& checked = mChecked.blades[i];
		DebugDraw::AddCapsule(checked.base, checked.tip, mRadius, mOverlaps[i] ? ContactColor : ActiveColor);
	}
}

/** @brief 補間の分割と衝突の両方に同じ正の半径を使うため、不正な入力は受け付けない
 * @param previous 編集または読込の直前に有効だった半径
 */
void WeaponHitbox::CheckRadius(float previous)
{
	if (std::isfinite(mRadius) && mRadius > 0.0f) return;
	std::cerr << "WeaponHitbox: Radius must be positive and finite\n";
	mRadius = previous;
}

/**
 * @brief Inspectorで不正な半径と骨の指定に気づけるようにする
 * @details
 * - 登録した値を編集し、正の有限値でない半径は直前の値へ戻す
 * - モデルに見つからない骨は設定欄にも警告を出す
 */
void WeaponHitbox::DebugComponent()
{
	const float previous = mRadius;
	Component::DebugComponent();
	CheckRadius(previous);
	const auto* skin = FindRenderer();
	if (skin && skin->GetMesh() && skin->GetMesh()->FindNodeIndex(mBoneName) < 0)
	{
		ImGui::TextColored(ImVec4(1, 0.7f, 0.3f, 1), "鉈の骨が見つかりません。");
		WarnMissingBone();
	}
}

/**
 * @brief 保存済みの判定設定を読み、半径が不正な場合は直前の値を使う
 * @details
 * - ボーン名、刃元・刃先、ワールド半径を登録済みのプロパティへ読み込む
 * - 不正な半径を判定の分割数や重なりの計算へ渡さないよう検証する
 * @param json シーンに保存された判定設定
 */
void WeaponHitbox::LoadComponent(const nlohmann::json& json)
{
	const float previous = mRadius;
	Component::LoadComponent(json);
	CheckRadius(previous);
}
