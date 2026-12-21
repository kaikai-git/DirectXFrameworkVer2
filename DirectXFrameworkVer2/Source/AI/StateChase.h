#pragma once
#include "IEnemyState.h"
#include "EnemyAIContext.h"

/**
 * @brief 敵の追跡ステート
 */
class StateChase :public IEnemyState
{
public:

	explicit StateChase(EnemyAIContext* context);

	void EnterState()override;
	void UpdateState(float deltaTime)override;
	void ExitState()override;
	bool AcceptsInterrupt(EnemyInterrupt interrupt) const override;

private:
	float mRepathInterval = 0.3f;
	float mRepathTimer = 0.0f;
	bool mIsResumingAfterAttack = false;	//攻撃へ移るために追跡を抜けたか。攻撃後に戻ったとき発見音を鳴らし直さないために使う

	//攻撃関連




	EnemyAIContext* mContext = nullptr;
};

