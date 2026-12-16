#pragma once

#include "Component.h"
#include "GameObject/GameObjectReference.h"
#include "IPoseModifier.h"

/** @brief 引きずられる女性の胴体を床に残したまま、右脚の関節を曲げて敵の左手に足首を合わせる */
class DragAnkleIK : public Component, public IPoseModifier
{
	DECLARE_COMPONENT(DragAnkleIK)

public:
	/**
	 * @brief 足首をつかむ敵の参照をInspectorに登録する
	 * @param owner 足首を引かれる女性
	 */
	explicit DragAnkleIK(GameObject* owner);
	int GetPoseModifierOrder() const override { return LimbIKPoseModifierOrder; }
	void ModifyPose(PoseModifierContext& context) override;

private:
	GameObjectReference mWarden;	///< 女性より先にポーズを計算する演出用の敵
};
