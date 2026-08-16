#include "ChaseState.h"
#include "GameObject.h"
#include "EnemyAIBlackBoard.h"
#include "Enemy/EnemyMover.h"
#include "EnemyStateMachine.h"

ChaseState::ChaseState(EnemyAIContext* context)
	: context(context)
{
}

void ChaseState::EnterState()
{
    mRepathTimer = 0.0f;

	if (context &&
		context->enemyAIBlackBoard &&
		context->enemyMover)
	{
		context->enemyMover->SetDestination(
			context->enemyAIBlackBoard->lastKnownPlayerPosition);
		mRepathTimer = mRepathInterval;
	}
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

    // プレイヤーを見失った場合は、後でSearchへ遷移する
    if (!blackboard->canSeePlayer)
    {
		//SearchStateを実装するまでは待機状態へ戻す
		context->stateMachine->ChangeState(EnemyStateType::IDLE);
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

}
