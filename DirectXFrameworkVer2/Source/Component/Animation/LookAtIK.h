#pragma once

#include "Component.h"
#include "IPoseModifier.h"
#include "System/Animation/LookAtSolver.h"
#include <cstdint>
#include <optional>

class LookAtIK : public Component, public IPoseModifier
{
	DECLARE_COMPONENT(LookAtIK)

public:
	/**
	 * @brief 首と頭の回転の分担と可動範囲を既定値で用意する
	 * @param owner この補正を掛ける GameObject
	 */
	explicit LookAtIK(GameObject* owner);

	/**
	 * @brief このフレームで首と頭を向ける位置を指定する
	 * @param worldPosition 見る位置（ワールド座標）
	 * @param weight クリップの視線から目標の視線への補間率（0～1）
	 */
	void SetTarget(const DirectX::SimpleMath::Vector3& worldPosition, float weight);

	int GetPoseModifierOrder() const override { return LookAtIKPoseModifierOrder; }
	void ModifyPose(PoseModifierContext& context) override;

private:
	struct Target
	{
		std::uint64_t frame;	///< 目標を受け付けたフレーム番号
		DirectX::SimpleMath::Vector3 position;	///< 見る位置（ワールド座標）
		float weight;	///< クリップの視線から目標の視線への補間率
	};

	LookAtSolver::Limits mLimits;	///< 首の回転の分担と左右・上下の可動範囲
	std::optional<Target> mPendingTarget;	///< 通常更新で受け付けた、このフレームの最後の目標
	std::optional<Target> mActiveTarget;	///< 最後に選んだ目標。Pause 中の姿勢を作り直すときにも使う
	bool mWarnedMissingHead = false;	///< 頭を特定できない間に警告を繰り返さないためのフラグ
};
