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
	float mRepathInterval = 0.3f;
	float mRepathTimer = 0.0f;

	//攻撃関連




	EnemyAIContext* mContext = nullptr;
};

