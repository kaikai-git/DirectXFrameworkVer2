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

	//調査時間は目的地へ到着してから減らし始める
	mInvestigationTimer = mInvestigationDuration;
    context->enemyMover->SetMoveState(EnemyMoveState::WALK);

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

    // 調査中に疑念度が最大になり、プレイヤーを発見した
    if (blackboard->IsPlayerDetected())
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
		return;
    }

	//経路が見つからず、目的地にも到着していない場合は調査を中断する
	if (!context->enemyMover->HasPath() &&!context->enemyMover->HasArrived())
	{
		context->stateMachine->ChangeState(EnemyStateType::IDLE);
		return;
	}

	//音の位置へ移動している間は調査時間を減らさない
	if (!context->enemyMover->HasArrived())
	{
		return;
	}

	mInvestigationTimer -= deltaTime;

    if (mInvestigationTimer <= 0.0f)
    {
        context->stateMachine->ChangeState(EnemyStateType::PATROL);
    }
}

void InvestigateState::ExitState()
{
}
