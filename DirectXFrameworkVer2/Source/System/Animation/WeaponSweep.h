#pragma once

#include <SimpleMath.h>
#include <array>

struct AnimationTimeRange;

namespace WeaponSweep
{
	/** @brief 同じ姿勢の刃元と刃先（ワールド座標） */
	struct Blade
	{
		DirectX::SimpleMath::Vector3 base;
		DirectX::SimpleMath::Vector3 tip;
	};

	inline constexpr int MaxSamples = 16;
	struct Samples
	{
		std::array<Blade, MaxSamples> blades;
		int count = 0;
		bool reachedLimit = false;
	};

	/** @brief 骨から見た刃の両端を、描画時点のワールド座標に移す */
	Blade ToWorld(const DirectX::SimpleMath::Vector3& localBase, const DirectX::SimpleMath::Vector3& localTip,
		const DirectX::SimpleMath::Matrix& boneToWorld);

	/** @brief 前後の姿勢の間から有効区間に重なる部分を切り、調べるカプセルの中心線を時刻順に返す */
	Samples SampleInterval(const Blade& previous, float previousTime, const Blade& current, float currentTime,
		const AnimationTimeRange& range, float radius);
}
