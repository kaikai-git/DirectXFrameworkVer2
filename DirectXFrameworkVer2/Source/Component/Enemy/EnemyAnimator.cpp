#include "EnemyAnimator.h"
#include "EnemyAIController.h"
#include "EnemyMover.h"
#include "GameObject.h"
#include "SkeletalMeshRenderer.h"

/**
 * @brief 設定値と確認専用値を登録し、InspectorとJSONで定義を共有する
 * @param owner 所有するゲームオブジェクト
 * @param updateOrder 更新順序
 */
EnemyAnimator::EnemyAnimator(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
	// 設定値の表示と永続化を同じ定義にまとめ、親クラスのPropertyにも追加する。
	RegisterStringProperty("IdleAnimation", "IdleAnimation", mIdleAnimationKey);
	RegisterStringProperty("WalkAnimation", "WalkAnimation", mWalkAnimationKey);
	RegisterStringProperty("RunAnimation", "RunAnimation", mRunAnimationKey);
	RegisterStringProperty("AttackAnimation", "AttackAnimation", mAttackAnimationKey);
	RegisterStringProperty("CurrentAnimation", "CurrentAnimation", mCurrentAnimationKey, PropertyFlags::Debug | PropertyFlags::ReadOnly);

}

void EnemyAnimator::StartRuntime()
{
	mEnemyAIController = mOwner->GetComponent<EnemyAIController>();
	mEnemyMover = mOwner->GetComponent<EnemyMover>();
	mSkeletalMeshRenderer = mOwner->GetComponent<SkeletalMeshRenderer>();
	UpdateAnimation();
}

void EnemyAnimator::UpdateRuntime(float deltaTime)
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

	if (state == EnemyStateType::Chase)
	{
		desiredAnimationKey = mRunAnimationKey;
	}
	else if (state == EnemyStateType::Attack)
	{
		desiredAnimationKey = mAttackAnimationKey;
	}
	else if (state == EnemyStateType::Patrol || state == EnemyStateType::Investigate || state == EnemyStateType::Search)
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
