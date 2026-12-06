#pragma once
#include "IEnemyState.h"

struct EnemyAIContext;

/**
 * @brief 移動を停止して、追跡中に決めた相手（壊せる物かプレイヤー）へ一度だけ攻撃する状態
 */
class StateAttack : public IEnemyState
{
private:
	EnemyAIContext* mContext = nullptr;
	float mElapsedTime = 0.0f;
	bool mIsBreakSwing = false;

public:
	explicit StateAttack(EnemyAIContext* context);
	void EnterState() override;
	void UpdateState(float deltaTime) override;
	void ExitState() override;
};
