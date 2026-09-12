#include "EnemyAnimator.h"
#include "EnemyAIController.h"
#include "EnemyMover.h"
#include "GameObject.h"
#include "SkeletalMeshRenderer.h"

EnemyAnimator::EnemyAnimator(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
	componentName = "EnemyAnimator";
}

void EnemyAnimator::Start()
{
	mEnemyAIController = mOwner->GetComponent<EnemyAIController>();
	mEnemyMover = mOwner->GetComponent<EnemyMover>();
	mSkeletalMeshRenderer = mOwner->GetComponent<SkeletalMeshRenderer>();
	UpdateAnimation();
}

void EnemyAnimator::Update(float deltaTime)
{
	UpdateAnimation();
}

/**
 * @brief AI状態と移動状況から再生するアニメーションを決定する
 */
void EnemyAnimator::UpdateAnimation()
{
	if (!mEnemyAIController || !mSkeletalMeshRenderer)
	{
		return;
	}

	std::string desiredAnimationKey = mIdleAnimationKey;
	const EnemyStateType state = mEnemyAIController->GetCurrentState();

	if (state == EnemyStateType::CHASE)
	{
		desiredAnimationKey = mRunAnimationKey;
	}
	else if (state == EnemyStateType::ATTACK)
	{
		desiredAnimationKey = mAttackAnimationKey;
	}
	else if (state == EnemyStateType::PATROL || state == EnemyStateType::INVESTIGATE || state == EnemyStateType::SEARCH)
	{
		desiredAnimationKey = mEnemyMover && mEnemyMover->HasPath() ? mWalkAnimationKey : mIdleAnimationKey;
	}

	if (desiredAnimationKey.empty() || desiredAnimationKey == mCurrentAnimationKey)
	{
		return;
	}

	mSkeletalMeshRenderer->SetAnimation(desiredAnimationKey);
	mSkeletalMeshRenderer->Play();
	mCurrentAnimationKey = desiredAnimationKey;
}

void EnemyAnimator::DebugComponent()
{
	ImGui::Text("Idle Animation: %s", mIdleAnimationKey.c_str());
	ImGui::Text("Walk Animation: %s", mWalkAnimationKey.c_str());
	ImGui::Text("Run Animation: %s", mRunAnimationKey.c_str());
	ImGui::Text("Attack Animation: %s", mAttackAnimationKey.c_str());
	ImGui::Text("Current Animation: %s", mCurrentAnimationKey.empty() ? "None" : mCurrentAnimationKey.c_str());
}

void EnemyAnimator::LoadComponent(const nlohmann::json& compJson)
{
	mIdleAnimationKey = compJson.value("IdleAnimation", mIdleAnimationKey);
	mWalkAnimationKey = compJson.value("WalkAnimation", mWalkAnimationKey);
	mRunAnimationKey = compJson.value("RunAnimation", mRunAnimationKey);
	mAttackAnimationKey = compJson.value("AttackAnimation", mAttackAnimationKey);
}

nlohmann::json EnemyAnimator::SaveComponent()
{
	nlohmann::json compJson;
	compJson["Type"] = componentName;
	compJson["IdleAnimation"] = mIdleAnimationKey;
	compJson["WalkAnimation"] = mWalkAnimationKey;
	compJson["RunAnimation"] = mRunAnimationKey;
	compJson["AttackAnimation"] = mAttackAnimationKey;
	return compJson;
}
