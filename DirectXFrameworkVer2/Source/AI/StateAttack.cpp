#include "StateAttack.h"
#include "EnemyAIContext.h"
#include "EnemyAIBlackBoard.h"
#include "EnemyStateMachine.h"
#include "Enemy/EnemyAttack.h"
#include "Enemy/EnemyMover.h"

StateAttack::StateAttack(EnemyAIContext* context) : mContext(context) {}

void StateAttack::EnterState()
{
	mElapsedTime = 0.0f;
	mHasAttacked = false;
	if (mContext && mContext->enemyMover) mContext->enemyMover->Stop();
}

/**
 * @brief ステートに入った時は一度だけ攻撃を行い、指定時間たつと追跡状態に遷移
 *
 * @param deltaTime
 */
void StateAttack::UpdateState(float deltaTime)
{
	//if (!context || !context->enemyAttack || !context->enemyAIBlackBoard || !context->stateMachine) return;
	GameObject* player = mContext->enemyAIBlackBoard->mPlayer;

	mElapsedTime += deltaTime;

	//攻撃タイミングになったら一度だけ攻撃
	if (!mHasAttacked && mElapsedTime >= mContext->enemyAttack->GetHitTiming())
	{
		mHasAttacked = true;
		mContext->enemyAttack->TryHit(player);
	}

	//ステートに滞在する時間を過ぎたら状態遷移
	if (mElapsedTime >= mContext->enemyAttack->GetAttackDuration())
	{
		mContext->stateMachine->ChangeState(EnemyStateType::Chase);
	}
}

void StateAttack::ExitState() {}
