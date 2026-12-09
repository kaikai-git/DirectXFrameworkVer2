#pragma once

#include "Component.h"
#include "IPoseModifier.h"
#include "System/Animation/LookAtSolver.h"
#include <cstdint>
#include <optional>

/**
 * @brief 顔を注目先へ向けるため、アニメーションで作った首と頭のポーズを補正する
 *
 * モデルのボーンマッピングから首と頭を探し、指定された目標と可動範囲に合わせて回す。
 */
class LookAtIK : public Component, public IPoseModifier
{
	DECLARE_COMPONENT(LookAtIK)

public:
	/**
	 * @brief 首で回す割合と左右・上下の角度制限を既定値で用意する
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
	/** @brief LateUpdateで使う視線の目標を、受け付けたフレーム番号・見る位置・補正の強さで記録する */
	struct Target
	{
		std::uint64_t frame;	///< 目標を受け付けたフレーム番号
		DirectX::SimpleMath::Vector3 position;	///< 見る位置（ワールド座標）
		float weight;	///< クリップの視線から目標の視線への補間率
	};

	LookAtSolver::Limits mLimits;	///< 首で回す割合と左右・上下の角度制限
	std::optional<Target> mPendingTarget;	///< 通常更新で受け付けた、このフレームの最後の目標
	std::optional<Target> mActiveTarget;	///< 最後に選んだ目標。Pause 中のポーズを作り直すときにも使う
	bool mWarnedMissingHead = false;	///< 頭を特定できない間に警告を繰り返さないためのフラグ
};
