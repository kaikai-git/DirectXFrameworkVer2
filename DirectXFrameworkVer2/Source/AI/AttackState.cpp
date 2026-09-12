#include "AttackState.h"
#include "EnemyAIContext.h"
#include "EnemyAIBlackBoard.h"
#include "EnemyStateMachine.h"
#include "Enemy/EnemyAttack.h"
#include "Enemy/EnemyMover.h"

AttackState::AttackState(EnemyAIContext* context) : context(context) {}

void AttackState::EnterState()
{
	mElapsedTime = 0.0f;
	mHasAttacked = false;
	if (context && context->enemyMover) context->enemyMover->Stop();
}

/**
 * @brief ステートに入った時は一度だけ攻撃を行い、指定時間たつと追跡状態に遷移
 *
 * @param deltaTime
 */
void AttackState::UpdateState(float deltaTime)
{
	//if (!context || !context->enemyAttack || !context->enemyAIBlackBoard || !context->stateMachine) return;
	GameObject* player = context->enemyAIBlackBoard->player;

	mElapsedTime += deltaTime;

	//攻撃タイミングになったら一度だけ攻撃
	if (!mHasAttacked && mElapsedTime >= context->enemyAttack->GetHitTiming())
	{
		mHasAttacked = true;
		context->enemyAttack->TryHit(player);
	}

	//ステートに滞在する時間を過ぎたら状態遷移
	if (mElapsedTime >= context->enemyAttack->GetAttackDuration())
	{
		context->stateMachine->ChangeState(EnemyStateType::CHASE);
	}
}

void AttackState::ExitState() {}
