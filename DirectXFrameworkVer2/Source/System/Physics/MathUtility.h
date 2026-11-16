#pragma once

#include <SimpleMath.h>
#include <algorithm>
#include <cmath>

/**
 * @brief 特定のクラスに属さない、ゲーム全体で共通して使う数学の関数群
 *
 * 向きの判定や値の補間のように、複数のコンポーネントが同じ計算を必要とするものを置く。
 * どれも数行の計算なので、呼び出しごとの関数呼び出しを避けられるようヘッダーにinlineで定義する。
 */
namespace MathUtility
{
	// 絶対値がこれ以下の値はゼロとみなす。ゲーム内で使う0.001以下のしきい値・許容誤差はすべてこの値にまとめている。
	// ・長さや長さの2乗：ほぼ長さが無く、正規化すると誤差が拡大されてNaNや極端な向きになるベクトルを除く
	// ・距離・時間・行列式・係数：ほぼゼロの値で割って結果が発散するのを防ぐ
	// ・速さ・重み・角度の差：動いていない、影響が無い、到着しているとみなす
	constexpr float ZeroEpsilon = 1.0e-6f;

	/**
	 * @brief 方向ベクトルを水平面へ投影し、単位ベクトルにする
	 *
	 * キャラクターの向きや視野のように高さを無視して扱う方向を、後続のDot積・Cross積で
	 * 角度の余弦・正弦としてそのまま使える形にそろえるために使う。
	 * @param direction 投影する方向。長さは問わない
	 * @param horizontal 水平な単位ベクトルの格納先。向きが定まらない場合はゼロベクトルが入る
	 * @return ほぼ真上・真下を向いている、または長さがほぼ無く、水平の向きが定まらない場合はfalse
	 */
	inline bool TryGetHorizontalDirection(
		const DirectX::SimpleMath::Vector3& direction,
		DirectX::SimpleMath::Vector3& horizontal)
	{
		const float lengthSquared = direction.x * direction.x + direction.z * direction.z;
		// ほぼゼロの長さで割ると誤差が大きく拡大されて向きが信用できなくなるため、割らずに失敗として返す。
		if (lengthSquared <= ZeroEpsilon)
		{
			horizontal = DirectX::SimpleMath::Vector3::Zero;
			return false;
		}
		const float inverseLength = 1.0f / std::sqrt(lengthSquared);
		horizontal = DirectX::SimpleMath::Vector3(direction.x * inverseLength, 0.0f, direction.z * inverseLength);
		return true;
	}

	/**
	 * @brief 水平な2方向の間の、上方向まわりの符号付き角度を求める
	 *
	 * Cross積のY成分が回す向きと角度の正弦、Dot積が余弦にあたるため、atan2で-π～πの角度が得られる。
	 * この角度で上方向まわりに回転させると、fromがtoに重なる。
	 * @param from 基準の水平な単位ベクトル
	 * @param to 目標の水平な単位ベクトル
	 * @return 角度（ラジアン）
	 */
	inline float CalculateYawAngle(
		const DirectX::SimpleMath::Vector3& from,
		const DirectX::SimpleMath::Vector3& to)
	{
		return std::atan2(from.Cross(to).y, from.Dot(to));
	}

	/**
	 * @brief 値がNaNや無限大の場合に、代わりの値を返す
	 *
	 * JSONやInspectorから入った不正な値をシェーダーや物理計算へ渡すと、結果全体がNaNになって描画や挙動が壊れるため、
	 * 使う直前にこの関数を通して安全な値へ置き換える。
	 * @param value 確かめる値
	 * @param fallback valueが有限でない場合に返す値
	 * @return valueが有限ならvalue、そうでなければfallback
	 */
	inline float FiniteOr(float value, float fallback)
	{
		if (std::isfinite(value))
		{
			return value;
		}
		return fallback;
	}

	/**
	 * @brief 0～1の進行率を、始まりと終わりで変化が緩やかになる曲線へ直す
	 *
	 * 3t^2-2t^3は両端で傾きが0になるため、一定の速さで補間したときに出る動き出しと止まり際の唐突さが消える。
	 * @param progress 進行率。0～1の外は両端に丸める
	 * @return 緩急を付けた進行率（0.0～1.0）
	 */
	inline float SmoothStep(float progress)
	{
		const float t = std::clamp(progress, 0.0f, 1.0f);
		return t * t * (3.0f - 2.0f * t);
	}

	/**
	 * @brief 目標へ滑らかに近づける補間の、このフレームの係数を求める
	 *
	 * 毎フレーム固定の係数で補間すると、フレームレートが高いほど速く目標へ着いてしまう。
	 * 1-exp(-速さ×経過時間)を係数にすると、フレームレートによらず同じ時間で同じだけ目標へ近づく。
	 * @param speed 近づく速さ。大きいほど早く目標へ着く
	 * @param deltaTime 前フレームからの経過時間
	 * @return Lerpへ渡す係数（0.0～1.0）
	 */
	inline float CalculateFollowRate(float speed, float deltaTime)
	{
		return 1.0f - std::exp(-speed * deltaTime);
	}
}
