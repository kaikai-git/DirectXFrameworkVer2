#include "HandMotion.h"
#include "Physics/MathUtility.h"
#include <algorithm>
#include <cmath>

using namespace DirectX::SimpleMath;

/** @brief 手先のモーションを補間するために、定義とキーフレームの時刻・回転を扱う処理 */
namespace
{
	/**
	 * @brief 手先を補間し、使用時刻を比較できるモーション定義かを調べる
	 * @param definition 検証するモーション定義
	 * @return 対応する座標系で、有限の値と有効な時刻を持つ場合は true
	 * @details
	 * - 基準座標系、キーフレームの有無、使用時刻の下限を確認する。
	 * - キーフレームは有限の値を持ち、開始時刻以降に重複なく並んでいることを確認する。
	 * - 使用時刻が最後のキーフレームを超えないことを確認する。
	 */
	bool IsValidDefinition(const HandMotionDefinition& definition)
	{
		if (definition.space != HandMotionSpace::Camera || definition.keys.empty() ||
			!std::isfinite(definition.useTime) || definition.useTime < 0.0f) return false;

		float previousTime = -1.0f;
		for (const HandMotionKey& key : definition.keys)
		{
			// 時刻が重複すると補間区間の長さが0になるため、順番と併せて検証する。
			if (!std::isfinite(key.time) || key.time < 0.0f || key.time <= previousTime ||
				!MathUtility::IsFinite(key.position) || !MathUtility::IsFinite(key.rotation)) return false;
			previousTime = key.time;
		}
		return definition.useTime <= previousTime;
	}

	/**
	 * @brief 再生の経過秒数をキーフレームと比較できる時刻に変換する
	 * @param definition 検証済みのモーション定義
	 * @param elapsed カーブ適用前の経過秒数
	 * @return カーブ適用後の開始からの秒数
	 * @details
	 * - 経過時間を動きの範囲に収め、カーブが無いか動きの長さが0なら秒数をそのまま返す。
	 * - 経過時間を割合へ変換してカーブを評価し、キーフレームで使う秒数に戻す。
	 */
	float GetMotionTime(const HandMotionDefinition& definition, float elapsed)
	{
		const float duration = definition.keys.back().time;
		const float clamped = std::clamp(elapsed, 0.0f, duration);
		if (duration == 0.0f || !definition.curve || definition.curve->GetKeys().empty()) return clamped;

		return definition.curve->Evaluate(clamped / duration) * duration;
	}

	/**
	 * @brief キーフレームのオイラー角を、回転の補間に使うクォータニオンへ変換する
	 * @param degrees X にピッチ、Y にヨー、Z にロールを指定した角度（度）
	 * @return キーフレームと同じ回転を表す単位クォータニオン
	 * @details
	 * - 有限でも非常に大きい角度を三角関数へ渡さずに済むよう、一周分の範囲に収める。
	 * - ピッチ・ヨー・ロールをラジアンに直し、既存の Transform と同じ軸の指定で回転を作る。
	 * - 球面線形補間に使えるようクォータニオンの長さを1にそろえる。
	 */
	Quaternion MakeKeyRotation(const Vector3& degrees)
	{
		const float pitch = DirectX::XMConvertToRadians(std::remainder(degrees.x, 360.0f));
		const float yaw = DirectX::XMConvertToRadians(std::remainder(degrees.y, 360.0f));
		const float roll = DirectX::XMConvertToRadians(std::remainder(degrees.z, 360.0f));
		Quaternion rotation = Quaternion::CreateFromYawPitchRoll(yaw, pitch, roll);
		rotation.Normalize();
		return rotation;
	}
}

/**
 * @details
 * - 定義と経過時間が無効な場合は出力を変更せず終了する。
 * - カーブ適用後の時刻からキーフレームを探す。先頭より前かキーフレーム上なら、そのキーフレームの位置と回転を使う。
 * - キーフレーム間は位置を直線で補間し、回転を単位クォータニオンの球面線形補間で求める。
 */
bool HandMotion::TryEvaluate(const HandMotionDefinition& definition, float elapsed, Vector3& position, Quaternion& rotation)
{
	if (!std::isfinite(elapsed) || !IsValidDefinition(definition)) return false;

	const float time = GetMotionTime(definition, elapsed);
	// 補間区間の右端を探す。時刻は最後のキーフレーム以下なので、右端は必ず見つかる。
	const auto right = std::lower_bound(definition.keys.begin(), definition.keys.end(), time,
		[](const HandMotionKey& key, float sampleTime) { return key.time < sampleTime; });
	if (right == definition.keys.begin() || right->time == time)
	{
		position = right->position;
		rotation = MakeKeyRotation(right->rotation);
		return true;
	}

	const HandMotionKey& left = *(right - 1);
	const float weight = (time - left.time) / (right->time - left.time);
	// 両端が大きな有限値でも、座標の差の計算で桁あふれしない補間を使う。
	position = Vector3(
		std::lerp(left.position.x, right->position.x, weight),
		std::lerp(left.position.y, right->position.y, weight),
		std::lerp(left.position.z, right->position.z, weight)
	);
	// 角度を軸ごとに補間すると 0 度をまたぐ回転で大回りするため、回転全体を短い経路で補間する。
	rotation = Quaternion::Slerp(MakeKeyRotation(left.rotation), MakeKeyRotation(right->rotation), weight);
	rotation.Normalize();
	return true;
}

float HandMotion::GetDuration(const HandMotionDefinition& definition)
{
	if (!IsValidDefinition(definition)) return 0.0f;
	return definition.keys.back().time;
}

/**
 * @details
 * - 無効な定義、負または有限でない経過時間、巻き戻しなら終了する。
 * - 今回の経過時間を変換し、使用時刻に達したかを確認する。
 * - 初回は開始から今回までを対象にする。次回以降は前回より後に使用時刻がある場合だけ通過とする。
 */
bool HandMotion::HasCrossedUseTime(const HandMotionDefinition& definition,
	std::optional<float> previousElapsed, float elapsed)
{
	if (!IsValidDefinition(definition) || !std::isfinite(elapsed) || elapsed < 0.0f ||
		(previousElapsed && (!std::isfinite(*previousElapsed) || *previousElapsed < 0.0f || *previousElapsed > elapsed)))
	{
		return false;
	}
	if (GetMotionTime(definition, elapsed) < definition.useTime) return false;

	// 前回の時刻を含めないため、カーブが平坦で前回と同じ時刻でも使用時刻を再検出しない。
	return !previousElapsed || GetMotionTime(definition, *previousElapsed) < definition.useTime;
}

/**
 * @details
 * - 定義の長さを調べ、長さが0なら開始時刻を返す。
 * - 使用時刻の割合をカーブで逆引きし、再生開始からの秒数に戻す。
 */
float HandMotion::GetUseElapsed(const HandMotionDefinition& definition)
{
	const float duration = GetDuration(definition);
	if (duration == 0.0f) return 0.0f;
	if (!definition.curve) return definition.useTime;
	return definition.curve->InverseEvaluate(definition.useTime / duration) * duration;
}
