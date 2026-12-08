#pragma once

#include <SimpleMath.h>
#include <vector>

class SkeletalMesh;

namespace LookAtSolver
{
	/** @brief 首と頭で視線を合わせるときの回転の分担と可動範囲 */
	struct Limits
	{
		float neckShare = 0.4f;	///< 首が受け持つ回転の割合（0～1）
		float maxYawDegrees = 70.0f;	///< 体の正面から左右へ向けられる最大角度（度）
		float maxPitchDegrees = 40.0f;	///< 水平から上下へ向けられる最大角度（度）
	};

	/**
	 * @brief バインド姿勢を基準に、ノードのローカル空間で体の正面に当たる軸を求める
	 * @param mesh バインド姿勢を持つモデル
	 * @param nodeIndex ノード番号
	 * @param bodyForward 体の正面を表す水平な単位ベクトル（ワールド空間）
	 * @param worldToRoot ワールド空間からモデルのルート空間への変換
	 * @return ノードのローカル空間での正面方向。拡大率によっては単位ベクトルにならない
	 */
	DirectX::SimpleMath::Vector3 CalculateNodeLocalForward(const SkeletalMesh& mesh, int nodeIndex,
		const DirectX::SimpleMath::Vector3& bodyForward, const DirectX::SimpleMath::Matrix& worldToRoot);

	/**
	 * @brief 可動範囲内で首と頭に回転を分担させ、目標へ視線を向ける
	 * @param mesh 骨の階層を持つモデル
	 * @param modelToWorld モデルからワールド空間への変換
	 * @param nodePose 補正する骨の姿勢行列
	 * @param headIndex 頭のノード番号
	 * @param neckIndex 首のノード番号。負の場合は頭だけを回す
	 * @param bodyDirection 体の正面方向（ワールド空間）
	 * @param target 見る位置（ワールド座標）
	 * @param weight クリップの視線から目標の視線への補間率（0～1）
	 * @param limits 首の分担と左右・上下の可動範囲
	 */
	void Apply(const SkeletalMesh& mesh, const DirectX::SimpleMath::Matrix& modelToWorld,
		std::vector<DirectX::SimpleMath::Matrix>& nodePose, int headIndex, int neckIndex,
		const DirectX::SimpleMath::Vector3& bodyDirection, const DirectX::SimpleMath::Vector3& target,
		float weight, const Limits& limits);
}
