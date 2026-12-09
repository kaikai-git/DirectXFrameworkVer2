#pragma once

#include <SimpleMath.h>
#include <vector>

class SkeletalMesh;

/** @brief 手首を目標位置に近づけるため、上腕と前腕の回転を求め、手の向きとともにモデルの骨の姿勢へ反映する */
namespace LimbIKSolver
{
	/** @brief 腕の補正で回すモデルのノード番号 */
	struct ArmNodes
	{
		int upper = -1;	///< 上腕。肩を支点に回す
		int lower = -1;	///< 前腕。肘を支点に回す
		int hand = -1;	///< 手。手首を支点に向きを調整する
		int twist = -1;	///< 前腕の回転を伝えるねじれ骨。無い場合は -1
	};

	/**
	 * @brief 腕を目標へ伸ばし、手首の向きを仕上げる
	 * @param mesh 骨の親子関係を持つモデル
	 * @param rootToWorld モデルのルート空間からワールド空間への変換
	 * @param nodePose 補正する骨の姿勢行列
	 * @param arm 肩・肘・手首・ねじれ骨のノード番号
	 * @param target 手首の目標位置（ワールド座標）
	 * @param rotation 手の目標の向き（ワールド空間）。nullptr ならクリップの向きを保つ
	 * @param maxReachRatio 上腕と前腕の長さの合計に対して伸ばせる割合
	 */
	void Apply(const SkeletalMesh& mesh, const DirectX::SimpleMath::Matrix& rootToWorld,
		std::vector<DirectX::SimpleMath::Matrix>& nodePose, const ArmNodes& arm,
		const DirectX::SimpleMath::Vector3& target, const DirectX::SimpleMath::Quaternion* rotation, float maxReachRatio);
}
