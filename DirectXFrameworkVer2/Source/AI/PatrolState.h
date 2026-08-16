#pragma once
#include "IEnemyState.h"
#include "EnemyAIContext.h"
#include <SimpleMath.h>
/**
 * @brief 巡回ステート
 */
class PatrolState : public IEnemyState
{
public:

	explicit PatrolState(EnemyAIContext* context);

	void EnterState()override;
	void UpdateState(float deltaTime)override;
	void ExitState()override;

	void TrySetNewPatrolPoint();

private:
	int trySetNewPatrolPointNum = 5;	//新しい経路をセットを試みる回数
	float arriveWaitTime = 2.0f;		//目的地に到着した時待機する時間
	float arriveWaitTimer = 0.0f;		//目的地に到着した時待機する時間

	EnemyAIContext* context = nullptr;
	DirectX::SimpleMath::Vector3 patrolPoint = DirectX::SimpleMath::Vector3::Zero;	//巡回地点の座標
};
