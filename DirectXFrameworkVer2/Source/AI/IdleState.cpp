#include "IdleState.h"
#include "GameObject.h"
#include "EnemyAIBlackBoard.h"
#include "Enemy/EnemyMover.h"
#include "Enemy/EnemyHearing.h"
#include "EnemyStateMachine.h"

IdleState::IdleState(EnemyAIContext* context) : mContext(context)
{
}

void IdleState::EnterState()
{
	if (mContext && mContext->enemyMover)
	{
		mContext->enemyMover->Stop();
	}
	mContext->enemyMover->SetMoveState(EnemyMoveState::Walk);

}


void IdleState::UpdateState(float deltaTime)
{
	if (!mContext ||
		!mContext->enemyAIBlackBoard ||
		!mContext->stateMachine)
	{
		return;
	}

	//疑念度が最大になり、プレイヤーを発見したら追跡状態にする
	if (mContext->enemyAIBlackBoard->IsPlayerDetected())
	{
		mContext->stateMachine->ChangeState(EnemyStateType::Chase);
		return;
	}

	//物音を聞いたらその調査状態に
	if (mContext->enemyAIBlackBoard->mHeardSound)
	{
		mContext->stateMachine->ChangeState(EnemyStateType::Investigate);
	}
 
}

void IdleState::ExitState()
{

}
