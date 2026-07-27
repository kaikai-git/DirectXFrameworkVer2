#pragma once
#include "IEnemyState.h"
#include "EnemyAIContext.h"

/**
 * @brief 敵の追跡ステート
 */
class ChaseState :public IEnemyState
{
	explicit ChaseState(EnemyAIContext* context);

	void EnterState()override;
	void UpdateState(float deltaTime)override;
	void ExitState()override;
	EnemyAIContext* context = nullptr;
};

