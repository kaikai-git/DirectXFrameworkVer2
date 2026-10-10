#include "ChaseState.h"
#include "GameObject.h"
#include "EnemyAIBlackBoard.h"
#include "Enemy/EnemyMover.h"
#include "EnemyStateMachine.h"
#include "Enemy/EnemyAttack.h"
#include "SoundManager.h"

ChaseState::ChaseState(EnemyAIContext* context)
	: context(context)
{
}

/**
 * @brief 追跡開始時に移動先を設定し、追跡用BGMへ切り替える
 */
void ChaseState::EnterState()
{
    mRepathTimer = 0.0f;

	if (context &&
		context->enemyAIBlackBoard &&
		context->enemyMover)
	{
		context->enemyMover->SetDestination(context->enemyAIBlackBoard->lastKnownPlayerPosition);
		mRepathTimer = mRepathInterval;
	}
	context->enemyMover->SetMoveState(EnemyMoveState::DASH);

	// 更新ごとに曲が先頭へ戻らないよう、追跡状態への遷移時にだけBGMを切り替える。
	SoundManager::GetInstance().SwitchBGM(BGM_LABEL::CHASE,0.2f);
}


void ChaseState::UpdateState(float deltaTime)
{
	if (!context ||
		!context->enemyAIBlackBoard ||
		!context->enemyMover ||
		!context->stateMachine)
	{
		return;
	}

    EnemyAIBlackBoard* blackboard = context->enemyAIBlackBoard;
	if (context->enemyAttack && context->enemyAttack->IsTargetInRange(blackboard->player))
	{
		context->stateMachine->ChangeState(EnemyStateType::ATTACK);
		return;
	}

    // プレイヤーを見失った場合は、Searchへ遷移する

	if (!blackboard->canSeePlayer)
	{
		context->stateMachine->ChangeState(EnemyStateType::SEARCH);

		return;
	}

    mRepathTimer -= deltaTime;

    if (mRepathTimer <= 0.0f)
    {
        context->enemyMover->SetDestination(blackboard->lastKnownPlayerPosition);

        mRepathTimer = mRepathInterval;
    }
}

void ChaseState::ExitState()
{
	// 状態機械はExitStateの前に遷移先を記録するため、攻撃へ移る場合は追跡BGMを維持する。
	if (context &&
		context->stateMachine &&
		context->stateMachine->GetCurrentState() == EnemyStateType::ATTACK)
	{
		return;
	}

	SoundManager::GetInstance().SwitchBGM(BGM_LABEL::ENVIROMENT,0.8f);

}
