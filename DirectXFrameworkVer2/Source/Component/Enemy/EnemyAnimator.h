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
	std::string mIdleAnimationKey = "Warden_Idle_v26";
	std::string mWalkAnimationKey = "Warden_Walk_v26";
	std::string mRunAnimationKey = "Warden_LongStride_v26";
	std::string mAttackAnimationKey = "Warden_Player_Overhead_v26";
	std::string mCurrentAnimationKey;

	void UpdateAnimation();
	/** @brief AIが使用する全クリップをゲーム進行前にキャッシュへ読み込む */
	void PreloadAnimations();

public:
	EnemyAnimator(GameObject* owner, const int& updateOrder = 50);
	void StartRuntime() override;
	void StartEditor() override;
	void LoadComponent(const nlohmann::json& compJson) override;
	void UpdateRuntime(float deltaTime) override;
};
