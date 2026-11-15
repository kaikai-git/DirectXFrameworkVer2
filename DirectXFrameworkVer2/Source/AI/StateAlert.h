#pragma once
#include "IEnemyState.h"
#include "EnemyAIContext.h"
#include <SimpleMath.h>

/**
 * @brief 警戒ステート
 */
class StateAlert : public IEnemyState
{
public:

	explicit StateAlert(EnemyAIContext* context);

	void EnterState()override;
	void UpdateState(float deltaTime)override;
	void ExitState()override;
	bool AcceptsInterrupt(EnemyInterrupt interrupt) const override;

private:


	EnemyAIContext* mContext = nullptr;
};
