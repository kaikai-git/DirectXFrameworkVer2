#include "CameraAnimation.h"
#include <imgui.h>
#include "Animation/Animator.h"
#include "SoundManager.h"
#include "Physics/MathUtility.h"
#include "SceneManager.h"
#include "Transform.h"
#include <algorithm>
#include <cmath>

using namespace DirectX::SimpleMath;

/** @brief カメラの時刻の精度とシーンへのキー配列の入出力を統一する */
namespace
{
	/**
	 * @brief 表示上の同じ秒数に複数のキーが重ならないよう、編集と選択の精度をそろえる
	 * @param time 入力した秒数
	 * @return ミリ秒単位に丸めた秒数
	 */
	float RoundSeconds(float time)
	{
		return static_cast<float>(std::round(time * 1000.0) / 1000.0);
	}

	/**
	 * @brief キーを時間順に挿入できるか調べる
	 * @param key 入力された時刻と構図
	 * @return 時刻が負ではなく全成分が有限の場合はtrue
	 */
	bool IsValidKey(const CameraKeyframe& key)
	{
		return key.time >= 0 && std::isfinite(key.time) &&
			MathUtility::IsFinite(key.position) && MathUtility::IsFinite(key.rotation);
	}

	/**
	 * @brief シーンに保存された1つの演出のキー配列を読み込む
	 * @param data カメラのコンポーネント設定
	 * @param name キー配列の保存名
	 * @param keys 全キーを復元できた場合だけ更新する配列
	 * @details
	 * - 各時刻とXYZの3要素を読み、不正な値があれば現在の設定を維持する
	 * - 時刻順に並べ、重複がなければまとめて反映する
	 */
	void LoadKeys(const nlohmann::json& data, const char* name, std::vector<CameraKeyframe>& keys)
	{
		if (!data.contains(name) || !data.at(name).is_array() || data.at(name).empty()) return;
		std::vector<CameraKeyframe> loaded;
		try
		{
			for (const nlohmann::json& item : data.at(name))
			{
				const nlohmann::json& p = item.at("Position");
				const nlohmann::json& r = item.at("Rotation");
				if (!p.is_array() || p.size() != 3 || !r.is_array() || r.size() != 3) return;
				CameraKeyframe key{ item.at("Time").get<float>(),
					{ p[0].get<float>(), p[1].get<float>(), p[2].get<float>() },
					{ r[0].get<float>(), r[1].get<float>(), r[2].get<float>() } };
				if (!IsValidKey(key)) return;
				key.time = RoundSeconds(key.time);
				loaded.push_back(key);
			}
		}
		catch (const nlohmann::json::exception&)
		{
			return;
		}
		std::sort(loaded.begin(), loaded.end(), [](const CameraKeyframe& a, const CameraKeyframe& b) { return a.time < b.time; });
		for (size_t i = 1; i < loaded.size(); ++i)
		{
			if (loaded[i - 1].time == loaded[i].time) return;
		}
		keys.swap(loaded);
	}

	/**
	 * @brief 位置と回転をXYZ順の配列にして全キーを保存する
	 * @param keys 保存する演出のキー
	 * @return シーンに書き込む時刻順の配列
	 */
	nlohmann::json SaveKeys(const std::vector<CameraKeyframe>& keys)
	{
		nlohmann::json data = nlohmann::json::array();
		for (const CameraKeyframe& key : keys)
		{
			data.push_back({ { "Time", key.time }, { "Position", { key.position.x, key.position.y, key.position.z } },
				{ "Rotation", { key.rotation.x, key.rotation.y, key.rotation.z } } });
		}
		return data;
	}
}

/**
 * @details
 * - 新規追加したカメラでも敵の正面から編集できるよう、開始キーを用意する
 * - 基準の敵とジャンプスケアのキーをシーンへ登録する
 */
CameraAnimation::CameraAnimation(GameObject* owner) : Component(owner)
{
	mKeys.push_back({ 0, { 0, 25, 22 }, { -10, 145, -3 } });
	RegisterGameObjectProperty("Enemy", "基準の敵", mEnemy);
	RegisterCustomProperty(PropertyFlags::Serialize, {},
		[this](const nlohmann::json& data)
		{
			LoadKeys(data, "JumpscareKeys", mKeys);
		},
		[this](nlohmann::json& data)
		{
			data["JumpscareKeys"] = SaveKeys(mKeys);
		});
}

/**
 * @details
 * - 基準となる敵の選択欄を表示する
 * - シーンへ保存できるEdit中だけタイムラインを開けるようにする
 */
void CameraAnimation::DebugComponent()
{
	Component::DebugComponent();
	if (!SceneManager::GetInstance().IsEditMode() || !ImGui::Button("カメラのタイムラインを開く")) return;

	mEditor.Open();
}

void CameraAnimation::UpdateEditor(float deltaTime)
{
	mEditor.Update(deltaTime);
}

std::optional<size_t> CameraAnimation::FindKey(float time) const
{
	const std::vector<CameraKeyframe>& keys = GetKeys();
	const float seconds = RoundSeconds(time);
	for (size_t i = 0; i < keys.size(); ++i)
	{
		if (keys[i].time == seconds) return i;
	}
	return std::nullopt;
}

/**
 * @details
 * - 変更先の番号と時刻、座標、角度を検査し、別のキーの時刻と重なれば取り消す
 * - 更新前のキーを除き、新しい時刻の位置に挿入して選択先の番号を返す
 */
std::optional<size_t> CameraAnimation::SetKey(CameraKeyframe key, std::optional<size_t> index)
{
	std::vector<CameraKeyframe>& keys = mKeys;
	if (!IsValidKey(key) || (index && *index >= keys.size())) return std::nullopt;
	key.time = RoundSeconds(key.time);
	const std::optional<size_t> existing = FindKey(key.time);
	if (existing && existing != index) return std::nullopt;
	if (index) keys.erase(keys.begin() + *index);
	const auto next = std::lower_bound(keys.begin(), keys.end(), key.time,
		[](const CameraKeyframe& current, float time) { return current.time < time; });
	const auto inserted = keys.insert(next, key);
	return static_cast<size_t>(inserted - keys.begin());
}

void CameraAnimation::RemoveKey(size_t index)
{
	std::vector<CameraKeyframe>& keys = mKeys;
	if (keys.size() > 1 && index < keys.size()) keys.erase(keys.begin() + index);
}

/**
 * @details
 * - 先頭より前と末尾より後は端の構図を指定時刻に複製する
 * - 区間内では位置と各軸の角度に同じ緩急を付けて補間する
 */
CameraKeyframe CameraAnimation::Evaluate(float time) const
{
	const std::vector<CameraKeyframe>& keys = GetKeys();
	// 数値欄に不正な値が渡っても区間検索が配列の外へ進まないようにする。
	if (!std::isfinite(time)) return keys.front();
	if (time <= keys.front().time) return { time, keys.front().position, keys.front().rotation };
	if (time >= keys.back().time) return { time, keys.back().position, keys.back().rotation };
	const auto next = std::upper_bound(keys.begin(), keys.end(), time,
		[](float seconds, const CameraKeyframe& key) { return seconds < key.time; });
	const CameraKeyframe& from = *std::prev(next);
	// キーを通過する瞬間に速度が急変しないよう、各区間の両端で減速する。
	const float t = MathUtility::SmoothStep((time - from.time) / (next->time - from.time));
	// ±180度の境界をまたぐときも短い方向へ回し、キーの追加時に各軸の編集値を保つ。
	Vector3 delta = next->rotation - from.rotation;
	delta.x = std::remainder(delta.x, 360.0f);
	delta.y = std::remainder(delta.y, 360.0f);
	delta.z = std::remainder(delta.z, 360.0f);
	return { time, Vector3::Lerp(from.position, next->position, t), from.rotation + delta * t };
}

/**
 * @details
 * - 指定時刻の角度と位置から敵に対するカメラの相対行列を作る
 * - 基準行列を掛けてワールド空間に移す
 */
Matrix CameraAnimation::GetCameraWorld(const Matrix& basis, float time) const
{
	const CameraKeyframe key = Evaluate(time);
	Matrix local = Matrix::CreateFromQuaternion(MathUtility::CreateRotationFromDegrees(key.rotation));
	local.Translation(key.position);
	// 行ベクトルの規約でカメラの相対ポーズを敵のワールド空間へ移す。
	return local * basis;
}

/**
 * @details
 * - 敵の足元と向きからプレビューの基準を作る
 * - ゲームと同じ構図を逆変換してビュー行列を求める
 */
Matrix CameraAnimation::GetView(Transform& enemy, float time) const
{
	// モデルの縮尺でカメラの距離が変わらないよう、足元の位置と向きだけを基準にする。
	Matrix basis = Matrix::CreateFromQuaternion(enemy.GetWorldRotation());
	basis.Translation(enemy.GetWorldPosition());
	return GetCameraWorld(basis, time).Invert();
}

/**
 * @details
 * - タイムラインを閉じてプレビュー音を止め、前回の掴み状態を解除する
 * - ジャンプスケアのクリップを事前に読み込む
 */
void CameraAnimation::StartRuntime()
{
	mEditor.Close();
	StopSounds();
	mCaptor.Clear();
	mCaptureTime = 0.0f;

	// 掴まれた瞬間にFBXの読み込みで画面が止まらないようにする。
	Animator::LoadAnimationClip(GetClipKey());
}

/**
 * @details
 * - 編集用の敵とは別に、実際に掴んだ敵を記録する
 * - 敵が向き直った瞬間の足元と向きに視点の基準を固定する
 */
void CameraAnimation::BeginCapture(GameObject& captor)
{
	mCaptor.Set(&captor);
	mCaptureTime = 0.0f;
	Transform* root = captor.GetTransform();
	// 演出の途中で敵が削除されても、最初の構図と同じ座標系で最後まで再生する。
	mCaptureBasis = Matrix::CreateFromQuaternion(root->GetWorldRotation());
	mCaptureBasis.Translation(root->GetWorldPosition());
}

/**
 * @details
 * - 掴みの演出を再生していない場合は、視点を変更せずに終了する
 * - 敵の再生時刻を取得し、クリップ終了後や敵の消滅後はゲームの経過時間で進める
 * - 通過した効果音を鳴らし、同じ時刻の視点をプレイヤーの子カメラに反映する
 */
void CameraAnimation::LateUpdateRuntime(float deltaTime)
{
	if (!IsCapturePlaying()) return;

	const float previous = mCaptureTime;
	GameObject* enemy = mCaptor.Get();
	Animator* animator = nullptr;
	if (enemy && enemy->IsActive()) animator = enemy->GetComponent<Animator>();
	const AnimationClip* clip = nullptr;
	if (animator && animator->IsEnabled()) clip = animator->GetBlender().GetClip();
	// 敵ごとの行動速度を変えても、顔の接近と視点がずれないようにする。
	if (clip && clip->key == GetClipKey() && animator->GetPlaybackSpeed() > 0.0f &&
		animator->IsPlaying() && previous < static_cast<float>(clip->GetDurationSeconds()))
	{
		mCaptureTime = animator->GetAnimationTime();
	}
	else
	{
		mCaptureTime += deltaTime;
	}
	mCaptureTime = (std::min)(mCaptureTime, GetDuration());
	PlaySounds(previous, mCaptureTime);

	const Matrix world = GetCameraWorld(mCaptureBasis, mCaptureTime);
	mTransform->SetWorldPosition(world.Translation());
	Matrix rotation = world;
	rotation.Translation(Vector3::Zero);
	if (Transform* parent = mTransform->GetParent())
	{
		// 親の回転が二重に掛からないよう、直交行列の転置でプレイヤーの向きだけを取り除く。
		rotation *= Matrix::CreateFromQuaternion(parent->GetWorldRotation()).Transpose();
	}
	mTransform->SetLocalRotation(Quaternion::CreateFromRotationMatrix(rotation));
}

void CameraAnimation::PlaySounds(float previousTime, float time) const
{
	// 顔が迫り始める時刻をまたいだフレームだけで鳴らし、低フレームレートでも鳴り損ねないようにする。
	constexpr float SoundTime = 0.035f;
	if (previousTime < SoundTime && SoundTime <= time)
	{
		SoundManager::GetInstance().PlaySE(SELabel::Jumpscare, 1.0f, mOwner);
	}
}

void CameraAnimation::StopSounds() const
{
	SoundManager::GetInstance().StopSE(SELabel::Jumpscare, mOwner);
}
