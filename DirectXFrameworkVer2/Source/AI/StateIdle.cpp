#include "StateIdle.h"
#include "GameObject.h"
#include "EnemyAIBlackBoard.h"
#include "Enemy/EnemyMover.h"
#include "Enemy/EnemyHearing.h"
#include "EnemyStateMachine.h"

StateIdle::StateIdle(EnemyAIContext* context) : mContext(context)
{
}

void StateIdle::EnterState()
{
	if (mContext && mContext->enemyMover)
	{
		mContext->enemyMover->Stop();
	}
	mContext->enemyMover->SetMoveState(EnemyMoveState::Walk);

}


void StateIdle::UpdateState(float deltaTime)
{
	// 待機中は自分からは何もせず、知覚による割り込み（AcceptsInterrupt）でだけ他のステートへ移る。
}

void StateIdle::ExitState()
{

}

bool StateIdle::AcceptsInterrupt(EnemyInterrupt interrupt) const
{
	// 疑念度が最大になり、プレイヤーを発見したら追跡状態に、物が当たったら振り向き、物音を聞いたら調査状態にする。
	return true;
}
