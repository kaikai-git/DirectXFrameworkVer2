#include "StateCook.h"
#include "EnemyAIBlackBoard.h"
#include "Enemy/EnemyMover.h"
#include "EnemyStateMachine.h"

StateCook::StateCook(EnemyAIContext* context) : mContext(context)
{
}

void StateCook::EnterState()
{
	if (!mContext || !mContext->enemyMover)
	{
		return;
	}

	// 調理台の前に置かれた位置と向きのまま作業させるため、残っている経路を捨ててその場に留まる。
	mContext->enemyMover->Stop();
	mContext->enemyMover->SetMoveState(EnemyMoveState::Walk);
}

void StateCook::UpdateState(float deltaTime)
{
	// 調理中は持ち場に留まり、知覚による割り込み（AcceptsInterrupt）でだけ他のステートへ移る。
}

void StateCook::ExitState()
{
}

bool StateCook::AcceptsInterrupt(EnemyInterrupt interrupt) const
{
	if (interrupt == EnemyInterrupt::HeardSound)
	{
		// 調理に集中しているので、足音や瓶の割れる音では持ち場を離れず、古時計の鐘だけに気付いて調べに向かう。
		// 調査ステートは開始時にBlackboardの最後に聞こえた位置へ向かうため、鐘を聞いたこのフレームで切り替える。
		return mContext && mContext->enemyAIBlackBoard &&
			mContext->enemyAIBlackBoard->mLastHeardLabel == SELabel::ClockChime;
	}

	// 調理中でもプレイヤーを見つけた場合は追跡する。
	// 体に物が当たった場合も、音と違って集中していても気付くため、手を止めて振り向く。
	return true;
}
