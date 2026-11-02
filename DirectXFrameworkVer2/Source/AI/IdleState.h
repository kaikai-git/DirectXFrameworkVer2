#pragma once
#include "IEnemyState.h"
#include "EnemyAIContext.h"

class IdleState : public IEnemyState
{
public:

	explicit IdleState(EnemyAIContext* context);

	void EnterState()override;
	void UpdateState(float deltaTime)override;
	void ExitState()override;

private:

	EnemyAIContext* mContext = nullptr;

};

