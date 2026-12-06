#pragma once
#include "IEnemyState.h"
#include "EnemyAIContext.h"
#include <SimpleMath.h>

/**
 * @brief 警戒ステート
 * プレイヤーが視界に居る状態ならその方向を見る。（このステートはどんな状態でもプレイヤーの方向を見つめてきて不自然なため削除するかも）
 */
class StateAlert : public IEnemyState
{
public:

	explicit StateAlert(EnemyAIContext* context);

	void EnterState()override;
	void UpdateState(float deltaTime)override;
	void ExitState()override;
	bool AcceptsInterrupt(EnemyInterrupt interrupt) const override;

private:


	EnemyAIContext* mContext = nullptr;
};
