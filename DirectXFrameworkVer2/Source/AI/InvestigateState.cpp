#include "InvestigateState.h"
#include "GameObject.h"
#include "EnemyAIBlackBoard.h"
#include "Enemy/EnemyMover.h"
#include "Enemy/EnemyHearing.h"
#include "EnemyStateMachine.h"


InvestigateState::InvestigateState(EnemyAIContext* context) : context(context)
{

}

void InvestigateState::EnterState()
{
    if (!context ||
        !context->enemyAIBlackBoard ||
        !context->enemyMover)
    {
        return;
    }

    mInvestigationPosition = context->enemyAIBlackBoard->lastHeardPosition;

    context->enemyMover->SetDestination(mInvestigationPosition);

    mInvestigationTimer = mInvestigationDuration;
}

void InvestigateState::UpdateState(float deltaTime)
{
    if (!context ||
        !context->enemyAIBlackBoard ||
        !context->enemyMover ||
        !context->stateMachine)
    {
        return;
    }

    EnemyAIBlackBoard* blackboard = context->enemyAIBlackBoard;

    // 調査中にプレイヤーを発見した
    if (blackboard->canSeePlayer)
    {
        context->stateMachine->ChangeState(EnemyStateType::CHASE);

        return;
    }

    // 新しい音を聞いたので調査地点を更新
    if (blackboard->heardSound)
    {
        mInvestigationPosition = blackboard->lastHeardPosition;

        context->enemyMover->SetDestination(mInvestigationPosition);

        mInvestigationTimer = mInvestigationDuration;
    }

    mInvestigationTimer -= deltaTime;

    if (mInvestigationTimer <= 0.0f)
    {
        context->stateMachine->ChangeState(EnemyStateType::IDLE);
    }
}

void InvestigateState::ExitState()
{
}
