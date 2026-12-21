#pragma once
#include "IEnemyState.h"

struct EnemyAIContext;

/** @briefプレイヤーを捕える　ゲームオーバー */
class StateGrab : public IEnemyState
{
	EnemyAIContext* mContext;

public:
	explicit StateGrab(EnemyAIContext* context);
	void EnterState() override;
	void UpdateState(float deltaTime) override {}
	void ExitState() override {}
};
