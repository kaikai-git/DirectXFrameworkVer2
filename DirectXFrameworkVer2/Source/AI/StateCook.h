#pragma once
#include "IEnemyState.h"
#include "EnemyAIContext.h"

/**
 * @brief キッチンで調理を続け、古時計の鐘を聞いたらその場所を調べに向かうステート
 *
 * 調理に集中しているため、古時計の鐘以外の物音では持ち場を離れない。
 * プレイヤーを見つけた場合だけは、他のステートと同じく追跡する。
 * 調理の動きと包丁の音はEnemyAnimatorがこのステートを見て再生する。
 */
class StateCook : public IEnemyState
{
public:

	explicit StateCook(EnemyAIContext* context);

	void EnterState()override;
	void UpdateState(float deltaTime)override;
	void ExitState()override;
	bool AcceptsInterrupt(EnemyInterrupt interrupt) const override;

private:

	EnemyAIContext* mContext = nullptr;

};
