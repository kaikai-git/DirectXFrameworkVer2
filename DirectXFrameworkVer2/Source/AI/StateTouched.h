#pragma once
#include "IEnemyState.h"
#include "EnemyAIContext.h"

/**
 * @brief 体に物が当たったとき、飛んできた方向へ振り向いて様子をうかがうステート
 *
 * プレイヤーの位置を直接は参照せず、触覚で分かった方向だけを向く。
 * 振り向いた先にプレイヤーが見えれば疑念度が上がり、他のステートと同じく警戒や追跡へ進む。
 * 当たった瓶が割れる音は足元で鳴るため、このステートの間は物音を調べに行かない。
 */
class StateTouched : public IEnemyState
{
public:

	explicit StateTouched(EnemyAIContext* context);

	void EnterState()override;
	void UpdateState(float deltaTime)override;
	void ExitState()override;
	bool AcceptsInterrupt(EnemyInterrupt interrupt) const override;

private:
	/** @brief 最後に接触した方向へ体を向け始め、様子をうかがう時間を数え直す */
	void BeginLooking();

	EnemyAIContext* mContext = nullptr;

	float mLookDuration = 1.5f;	// 振り向き終えてから、その方向を見続ける時間
	float mLookTimer = 0.0f;	// 見終えるまでの残り時間
};
