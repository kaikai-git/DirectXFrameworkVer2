#pragma once
#include "IEnemyState.h"
#include "EnemyAIContext.h"
#include "LookAroundMotion.h"
#include "PeekAction.h"
#include <SimpleMath.h>
#include <cstddef>
#include <vector>

class PatrolPointComponent;

/**
 * @brief 巡回ステート
 *
 * 敵がEnemyAreaAwarenessを持ち、Patrol By Unseenが有効な場合は、長く見ていない場所（未確認度の高い場所）を選んで見に行く。
 * 向かう途中でその場所が見えたら、着くのを待たずに次の場所を選び直す。着いたら左右を見回してから次の場所を選ぶ。
 * 巡回地点は使わず、行き先を選べない間も待機へは移らずに選び直し続ける。
 * 敵がEnemyPeekPlannerを持ち、行き先が家具の陰にあって覗き場所から確かめられる場合は、行き先へ回り込む代わりに
 * 覗き場所の立ち位置へ向かい、家具に手をついて覗き込んでから、見回し終えたときと同じように次の場所を選ぶ。
 * 家具の陰は視界の観測で見えないため未確認度が上がりやすく、覗き込まないと何度もその場所まで回り込むことになる。
 *
 * それ以外の敵は、PatrolRouteComponentに登録された地点を、登録順に回る。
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

	/** @brief 未確認度で選んだ、今向かっている場所のノードの番号。巡回地点を回っている場合や、行き先が無い場合は-1 */
	int GetTargetNode() const { return mTargetNode; }

	/** @brief 未確認度で行き先を選んで巡回しているか。falseなら巡回地点を順に回っている */
	bool IsUnseenPatrol() const { return mIsUnseenPatrol; }

	PeekAction::Phase GetPeekPhase() const { return mPeek.GetPhase(); }

private:
	/**
	 * @brief 巡回地点を登録順に回る
	 * @param deltaTime 前フレームからの経過時間
	 */
	void UpdateRoutePatrol(float deltaTime);

	/**
	 * @brief 長く見ていない場所を選んで見に行き、着いたら見回してから次の場所を選ぶ
	 * @param deltaTime 前フレームからの経過時間
	 */
	void UpdateUnseenPatrol(float deltaTime);

	/**
	 * @brief 未確認度から次の行き先を選び、移動を始める
	 *
	 * 経路を作れなかった場所は除外して選び直す。
	 * 選べなかった場合は立ち止まって行き先を-1にし、UpdateUnseenPatrolが一定間隔で選び直す。
	 */
	void SelectUnseenTarget();

	/**
	 * @brief 今の行き先を、選んだ後に見たか調べる
	 * @return 行き先が見えて未確認度が下がった場合、またはグリッドの作り直しで行き先の番号が無くなった場合はtrue
	 */
	bool IsTargetSeen() const;

	/**
	 * @brief 今向かっている目的地のノードを変え、EnemyAreaAwarenessのデバッグ表示にも同じノードを知らせる
	 *
	 * mTargetNodeの書き換えはすべてこの関数を通し、表示する目的地がステートの目的地とずれないようにする。
	 * @param nodeIndex 目的地のノードの番号。目的地が無い場合は-1
	 */
	void SetTargetNode(int nodeIndex);

	/** @brief 着いた場所で、左右を1回ずつ見回し始める */
	void BeginLookingAround();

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
	float mWaitTimer = 0.0f;			//待機（未確認度の巡回では見回し）が終わるまでの残り時間
	bool mIsWaiting = false;			//地点に到着して待機しているか。falseの間は地点へ移動している
	std::size_t mPathLossCount = 0;		//地点へ到着できないまま、経路を続けて失った回数

	// 未確認度で巡回するときの設定
	// 行き先を選ぶとき、未確認度を距離で割り引く目安（ワールド単位）。この距離だけ離れた場所は、未確認度が半分のすぐそばの場所と同じ評価になる。
	// AlphaSceneの敵の視界の距離と同じにし、視界1つ分も離れた場所へは、近くの場所より明らかに長く見ていない場合だけ向かわせる。
	float mTargetDistanceScale = 100.0f;
	// 行き先にする最短の距離（ワールド単位）。これより近い場所は着いた後の見回しで見えるため、わざわざ歩いて見に行かない。
	//数歩だけ歩いては立ち止まる足踏みのような動きを防ぐ。
	float mMinTargetDistance = 30.0f;

	// 行き先が見えたかを確かめる間隔。見えていれば選び直すため経路探索を伴い、毎フレームは行わない。
	// 視界の観測も1フレームに数本のレイで少しずつ進むため、これより細かく確かめても判断はほとんど変わらない。
	float mRetargetInterval = 0.5f;

	bool mIsUnseenPatrol = false;		// 未確認度で行き先を選んで巡回しているか
	int mTargetNode = -1;				// 今向かっている場所のノードの番号
	// 行き先を選んだときの、その場所の未確認度。
	// 未確認度は見ていない間は増える（上限の1で止まる）だけで、下がるのは見たときだけなので、これより下がっていれば見えたと分かる。
	float mTargetUnseen = 0.0f;
	float mRetargetTimer = 0.0f;		// 次に行き先が見えたかを確かめる（行き先が無い間は選び直す）までの残り時間
	std::vector<int> mUnreachableNodes;	// 経路を作れなかったため、次にどこかへ着くまで行き先に選ばないノード
	LookAroundMotion mLookAround;		// 着いた場所で左右を見回す首振り
	PeekAction mPeek;					// 行き先が家具の陰にあるとき、回り込む代わりに覗き込んで確かめる動き。未確認度で巡回するときだけ使う
};
