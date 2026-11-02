#pragma once
#include "IEnemyState.h"
#include "EnemyAIContext.h"
#include <SimpleMath.h>

/**
 * @brief 警戒ステート
 */
class AlertState : public IEnemyState
{
public:

	explicit AlertState(EnemyAIContext* context);

	void EnterState()override;
	void UpdateState(float deltaTime)override;
	void ExitState()override;

private:


	EnemyAIContext* mContext = nullptr;
};
