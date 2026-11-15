#include "StateInvestigate.h"
#include "GameObject.h"
#include "EnemyAIBlackBoard.h"
#include "Enemy/EnemyMover.h"
#include "Enemy/EnemyHearing.h"
#include "EnemyStateMachine.h"


StateInvestigate::StateInvestigate(EnemyAIContext* context) : mContext(context)
{

}

void StateInvestigate::EnterState()
{
    if (!mContext ||
        !mContext->enemyAIBlackBoard ||
        !mContext->enemyMover)
    {
        return;
    }

    mInvestigationPosition = mContext->enemyAIBlackBoard->mLastHeardPosition;

    // 音は壁や天井でも鳴り、その位置へ直接は歩いて行けないため、到達できる範囲で音源に近い地点を調べる。
    mContext->enemyMover->SetDestinationNear(mInvestigationPosition);

	//調査時間は目的地へ到着してから減らし始める
	mInvestigationTimer = mInvestigationDuration;
    mContext->enemyMover->SetMoveState(EnemyMoveState::Walk);

}

void StateInvestigate::UpdateState(float deltaTime)
{
    if (!mContext || !mContext->CanUpdateMovingState())
    {
        return;
    }

    EnemyAIBlackBoard* blackboard = mContext->enemyAIBlackBoard;

    // 新しい音を聞いたので調査地点を更新
    if (blackboard->mHeardSound)
    {
        mInvestigationPosition = blackboard->mLastHeardPosition;

        mContext->enemyMover->SetDestinationNear(mInvestigationPosition);

        mInvestigationTimer = mInvestigationDuration;
		return;
    }

	//経路が見つからず、目的地にも到着していない場合は調査を中断する
	if (mContext->enemyMover->HasLostPath())
	{
		mContext->stateMachine->ChangeState(EnemyStateType::Idle);
		return;
	}

	//音の位置へ移動している間は調査時間を減らさない
	if (!mContext->enemyMover->HasArrived())
	{
		return;
	}

	mInvestigationTimer -= deltaTime;

    if (mInvestigationTimer <= 0.0f)
    {
        mContext->stateMachine->ChangeState(EnemyStateType::Patrol);
    }
}

void StateInvestigate::ExitState()
{
}

bool StateInvestigate::AcceptsInterrupt(EnemyInterrupt interrupt) const
{
	// 調査中に疑念度が最大になり、プレイヤーを発見した場合と、体に物が当たった場合は調査を中断する。
	// 新しい物音は調査をやめるのではなく調査地点の更新として扱うため、割り込みにせずUpdateStateで処理する。
	return interrupt != EnemyInterrupt::HeardSound;
}
