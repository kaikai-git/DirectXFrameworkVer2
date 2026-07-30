#pragma once
#include "IEnemyState.h"
#include "EnemyAIContext.h"

/**
 * @brief 敵の追跡ステート
 */
class ChaseState :public IEnemyState
{
public:

	explicit ChaseState(EnemyAIContext* context);

	void EnterState()override;
	void UpdateState(float deltaTime)override;
	void ExitState()override;

private:

	EnemyAIContext* context = nullptr;
};

