#pragma once
#include "IEnemyState.h"
#include "EnemyAIContext.h"
#include <SimpleMath.h>
#include <cstddef>

class PatrolPointComponent;

/**
 * @brief 巡回ステート
 *
 * 敵のPatrolRouteComponentに登録された地点を、登録順に回る。
 * 今どの地点を目指しているかはPatrolRouteComponentが持つため、追跡や調査で中断されても、
 * 復帰したときは中断前に目指していた地点から再開する。
 * 使える地点が1つも無い場合は待機ステートへ移る。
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
	/**
	 * @brief 今目指している地点から順に、使える最初の地点へ移動を始める
	 *
	 * 削除された地点、無効な地点、経路を作れない地点は飛ばす。すでにその地点に居る場合は、移動せずに待機を始める。
	 * @return 移動または待機を始められた場合はtrue。使える地点が1つも無い場合はfalse
	 */
	bool TryMoveToUsablePoint();

	/**
	 * @brief 指定した地点に、経路探索を行わなくてよいほど近くに居るか調べる
	 * @param point 調べる巡回地点
	 * @return すでに地点に居るとみなせる場合はtrue
	 */
	bool IsAtPoint(const PatrolPointComponent& point) const;

	/**
	 * @brief 到着した地点で、その地点に設定された時間の待機を始める
	 * @param point 到着した巡回地点
	 */
	void BeginWaiting(const PatrolPointComponent& point);

	EnemyAIContext* mContext = nullptr;
	float mWaitTimer = 0.0f;			//待機終了までの残り時間
	bool mIsWaiting = false;			//地点に到着して待機しているか。falseの間は地点へ移動している
	std::size_t mPathLossCount = 0;		//地点へ到着できないまま、経路を続けて失った回数
};
