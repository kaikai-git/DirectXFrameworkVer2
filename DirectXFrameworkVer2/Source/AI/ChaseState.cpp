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
}


void ChaseState::UpdateState(float deltaTime)
{
    EnemyAIBlackBoard* blackboard = context->enemyAIBlackBoard;

    // プレイヤーを見失った場合は、後でSearchへ遷移する
    if (!blackboard->canSeePlayer)
    {
        context->stateMachine->ChangeState(EnemyStateType::INVESTIGATE);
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
