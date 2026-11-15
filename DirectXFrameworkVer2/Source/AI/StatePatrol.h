#pragma once
#include "IEnemyState.h"
#include "EnemyAIContext.h"
#include <SimpleMath.h>
/**
 * @brief 巡回ステート
 */
class StatePatrol : public IEnemyState
{
public:

	explicit StatePatrol(EnemyAIContext* context);

	void EnterState()override;
	void UpdateState(float deltaTime)override;
	void ExitState()override;
	bool AcceptsInterrupt(EnemyInterrupt interrupt) const override;

private:
	bool TrySetNewPatrolPoint();

	int mTrySetNewPatrolPointCount = 5;	//新しい経路の設定を試みる最大回数
	float mPatrolRadius = 10.0f;			//現在位置から巡回地点を探す半径
	float mArriveWaitTime = 2.0f;			//目的地に到着してから待機する時間
	float mArriveWaitTimer = 0.0f;		//待機終了までの残り時間

	EnemyAIContext* mContext = nullptr;
	DirectX::SimpleMath::Vector3 mPatrolPoint = DirectX::SimpleMath::Vector3::Zero;	//現在設定している巡回地点
};
