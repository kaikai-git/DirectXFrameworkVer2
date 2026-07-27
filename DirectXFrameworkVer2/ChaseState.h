#pragma once
#include "IEnemyState.h"

/**
 * @brief 敵の追跡ステート
 */
class ChaseState :public IEnemyState
{
	void EnterState()override;
	void UpdateState(float deltaTime)override;
	void ExitState()override;
};

