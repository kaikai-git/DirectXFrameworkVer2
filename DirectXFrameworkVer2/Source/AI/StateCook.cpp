#include "StateCook.h"
#include "Enemy/EnemyMover.h"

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

bool StateCook::AcceptsInterrupt(EnemyInterrupt) const
{
	// 調理中も発見・接触・物音の優先順位はEnemyStateMachineの共通ルールに従う。
	return true;
}
