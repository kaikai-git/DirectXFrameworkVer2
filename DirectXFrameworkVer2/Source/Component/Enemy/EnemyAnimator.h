#pragma once
#include "Component.h"
#include <string>

class EnemyAIController;
class EnemyMover;
class SkeletalMeshRenderer;

/**
 * @brief 敵AIの状態と移動状況に応じてアニメーションを切り替える
 */
class EnemyAnimator : public Component
{
	DECLARE_COMPONENT(EnemyAnimator)

private:
	EnemyAIController* mEnemyAIController = nullptr;
	EnemyMover* mEnemyMover = nullptr;
	SkeletalMeshRenderer* mSkeletalMeshRenderer = nullptr;
	std::string mIdleAnimationKey = "BagMan_Idle";
	std::string mWalkAnimationKey = "BagMan_Walk";
	std::string mRunAnimationKey = "BagMan_Run";
	std::string mAttackAnimationKey = "BagMan_Attack";
	std::string mCurrentAnimationKey;

	void UpdateAnimation();

public:
	EnemyAnimator(GameObject* owner, const int& updateOrder = 50);
	void Start() override;
	void Update(float deltaTime) override;
	void DebugComponent() override;
	void LoadComponent(const nlohmann::json& compJson) override;
	nlohmann::json SaveComponent() override;
};
