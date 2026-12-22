#pragma once

#include <SimpleMath.h>
#include <vector>

class SkeletalMesh;

namespace LookAtSolver
{
	/** @brief 顔を無理なく目標へ向けるため、首で回す割合と左右・上下の角度制限をまとめる */
	struct Limits
	{
		float neckShare = 0.4f;	///< 必要な角度のうち首で回す割合。0.4 なら首で40%回し、頭で残りを合わせる
		float maxYawDegrees = 70.0f;	///< 体の正面から左右へ向けられる最大角度（度）
		float maxPitchDegrees = 40.0f;	///< 水平から上下へ向けられる最大角度（度）
	};

	/**
	 * @brief バインドポーズを基準に、ノードのローカル空間で体の正面に当たる軸を求める
	 * @param mesh バインドポーズを持つモデル
	 * @param nodeIndex ノード番号
	 * @param bodyForward 体の正面を表す水平な単位ベクトル（ワールド空間）
	 * @param worldToRoot ワールド空間からモデルのルート空間への変換
	 * @return ノードのローカル空間での正面方向。スケールによっては単位ベクトルにならない
	 */
	DirectX::SimpleMath::Vector3 CalculateNodeLocalForward(const SkeletalMesh& mesh, int nodeIndex,
		const DirectX::SimpleMath::Vector3& bodyForward, const DirectX::SimpleMath::Matrix& worldToRoot);

	/**
	 * @brief 可動範囲内で首を回し、残りの角度を頭で合わせて視線を目標へ向ける
	 * @param mesh ボーンの階層を持つモデル
	 * @param modelToWorld モデルからワールド空間への変換
	 * @param nodePose 補正するボーン行列
	 * @param headIndex 頭のノード番号
	 * @param neckIndex 首のノード番号。負の場合は頭だけを回す
	 * @param bodyDirection 体の正面方向（ワールド空間）
	 * @param target 見る位置（ワールド座標）
	 * @param weight クリップの視線から目標の視線への補間率（0～1）
	 * @param limits 首で回す割合と左右・上下の角度制限
	 */
	void Apply(const SkeletalMesh& mesh, const DirectX::SimpleMath::Matrix& modelToWorld,
		std::vector<DirectX::SimpleMath::Matrix>& nodePose, int headIndex, int neckIndex,
		const DirectX::SimpleMath::Vector3& bodyDirection, const DirectX::SimpleMath::Vector3& target,
		float weight, const Limits& limits);
}
