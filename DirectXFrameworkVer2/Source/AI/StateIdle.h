#pragma once
#include "IEnemyState.h"
#include "EnemyAIContext.h"

class StateIdle : public IEnemyState
{
public:

	explicit StateIdle(EnemyAIContext* context);

	void EnterState()override;
	void UpdateState(float deltaTime)override;
	void ExitState()override;
	bool AcceptsInterrupt(EnemyInterrupt interrupt) const override;

private:

	EnemyAIContext* mContext = nullptr;

};

