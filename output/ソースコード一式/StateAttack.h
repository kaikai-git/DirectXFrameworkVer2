#pragma once
#include "IEnemyState.h"

struct EnemyAIContext;

/**
 * @brief 移動を停止して、追跡中に決めた相手（壊せる物かプレイヤー）へ一度だけ攻撃する状態
 */
class StateAttack : public IEnemyState
{
private:
	/** @brief 振り始めに決める攻撃対象の種類 */
	enum class AttackTarget
	{
		Player,
		BreakableObject,
	};

	EnemyAIContext* mContext = nullptr;
	float mTimeWithoutPoseProgress = 0.0f;	///< 描画した攻撃姿勢が進まなかったゲーム内秒数
	float mLastPlaybackTime = 0.0f;	///< 緩急による意図的なためを停止と区別するためのカーブ適用前の時刻
	AttackTarget mAttackTarget = AttackTarget::Player;

public:
	explicit StateAttack(EnemyAIContext* context);
	void EnterState() override;
	void UpdateState(float deltaTime) override;
	void ExitState() override;
};
