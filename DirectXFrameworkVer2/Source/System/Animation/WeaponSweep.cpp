#include "WeaponSweep.h"
#include "AnimationEvent.h"
#include <algorithm>
#include <cmath>

using DirectX::SimpleMath::Matrix;
using DirectX::SimpleMath::Vector3;

namespace
{
	/** @brief 回転で動いた刃先も拾えるよう、中心ではなく刃元と刃先それぞれの軌跡を弦で近似する
	 * @param a 始点の刃
	 * @param b 終点の刃
	 * @param rate 始点からの割合
	 * @return 補間した刃の両端
	 */
	WeaponSweep::Blade InterpolateBlade(const WeaponSweep::Blade& a, const WeaponSweep::Blade& b, float rate)
	{
		return {Vector3::Lerp(a.base, b.base, rate), Vector3::Lerp(a.tip, b.tip, rate)};
	}
}

/** @brief 保存した骨の行列を両端に掛け、体が動く前に描画した鉈の位置を再現する
 * @param localBase 骨から見た刃元
 * @param localTip 骨から見た刃先
 * @param boneToWorld 評価済みの骨のワールド行列
 * @return ワールド座標での刃の両端
 */
WeaponSweep::Blade WeaponSweep::ToWorld(const Vector3& localBase, const Vector3& localTip, const Matrix& boneToWorld)
{
	return {Vector3::Transform(localBase, boneToWorld), Vector3::Transform(localTip, boneToWorld)};
}

/**
 * @brief 1フレームで区間の両端を通り過ぎても、その区間内のカプセルを時刻順に求める
 * @details
 * - 前回から今回の半開区間を、有効区間の開始と終了で切り取る
 * - 切り取った両端の刃元・刃先から、半径を基準に標本数を決める
 * - 終了を含まない等間隔の位置で刃の中心線を補間する
 * @param previous 前の姿勢の刃
 * @param previousTime 前の姿勢のクリップ秒
 * @param current 新しい姿勢の刃
 * @param currentTime 新しい姿勢のクリップ秒
 * @param range 有効な半開区間
 * @param radius ワールド単位のカプセル半径
 * @return 時刻順の標本と、個数が上限に達したかどうか
 */
WeaponSweep::Samples WeaponSweep::SampleInterval(const Blade& previous, float previousTime,
	const Blade& current, float currentTime, const AnimationTimeRange& range, float radius)
{
	Samples result{};
	const float start = (std::max)(previousTime, range.start);
	const float end = (std::min)(currentTime, range.end);
	if (!(radius > 0.0f) || !std::isfinite(radius) || !(start < end)) return result;

	// 切り取る前の全フレームに対する割合で、区間内の刃の始点・終点を求める。
	const float duration = currentTime - previousTime;
	const Blade first = InterpolateBlade(previous, current, (start - previousTime) / duration);
	const Blade last = InterpolateBlade(previous, current, (end - previousTime) / duration);
	const float travel = (std::max)((last.base - first.base).Length(), (last.tip - first.tip).Length());
	if (!std::isfinite(travel)) return result;
	const float required = std::ceil(travel / radius);
	// 回転だけでも遠い側の先端は動く。個数上限で計算負荷を制限し、精度が下がる振りは呼び出し側に伝える。
	result.reachedLimit = required >= MaxSamples;
	result.count = static_cast<int>(std::clamp(required, 1.0f, static_cast<float>(MaxSamples)));
	for (int i = 0; i < result.count; ++i)
	{
		// 開始を含み終了を含まない。次の区間との境目に同じカプセルを二重に置かない。
		result.blades[i] = InterpolateBlade(first, last, static_cast<float>(i) / result.count);
	}
	return result;
}
