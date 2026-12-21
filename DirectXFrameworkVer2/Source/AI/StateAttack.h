#pragma once
#include "IEnemyState.h"

struct EnemyAIContext;

/**
 * @brief 敵が移動を止め、追跡中に選んだ障害物に一度だけ鉈を振るステート
 */
class StateAttack : public IEnemyState
{
private:
	EnemyAIContext* mContext = nullptr;
	float mTimeWithoutPoseProgress = 0.0f;	///< 描画した攻撃姿勢が進まなかったゲーム内秒数
	float mLastPlaybackTime = 0.0f;	///< 緩急による意図的なためを停止と区別するためのカーブ適用前の時刻

public:
	explicit StateAttack(EnemyAIContext* context);
	void EnterState() override;
	void UpdateState(float deltaTime) override;
	void ExitState() override;
};
