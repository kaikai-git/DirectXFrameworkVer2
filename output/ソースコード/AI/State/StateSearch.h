#pragma once
#include "IEnemyState.h"
#include "EnemyAIContext.h"
#include "LookAroundMotion.h"
#include "PeekAction.h"
#include <SimpleMath.h>
#include <vector>

/**
 * @brief 見失ったプレイヤーを探すステート
 *
 * 敵がEnemyAreaAwarenessを持ち、存在確率で見失ったプレイヤーの居場所を推測できている場合は、確率が高く歩いて近い場所へ向かう。
 * 向かう途中でその場所を見通せて確率が下がったら、着くのを待たずに次の場所を選び直す。着いたら少し見回してから次の場所を選ぶ。
 * 確率のある場所をすべて確かめて推測できなくなるか、長く探しても見つからなければ巡回へ戻る。
 * 推測が無い場合は、最後に見た位置へ向かって見回し、一定時間で巡回へ戻る。
 * 敵がEnemyPeekPlannerを持ち、行き先が家具の陰にあって覗き場所から確かめられる場合は、行き先へ回り込む代わりに
 * 覗き場所の立ち位置へ向かい、家具に手をついて覗き込んでから、見回し終えたときと同じように次へ進む。
 */
class StateSearch : public IEnemyState
{
public:

	explicit StateSearch(EnemyAIContext* context);

	void EnterState()override;
	void UpdateState(float deltaTime)override;
	void ExitState()override;
	bool AcceptsInterrupt(EnemyInterrupt interrupt) const override;

	/** @brief 存在確率で選んだ、今向かっている場所のノードの番号。最後に見た位置を探している場合や、行き先が無い場合は-1 */
	int GetTargetNode() const { return mTargetNode; }

	/** @brief 存在確率をたどって探しているか。falseなら最後に見た位置を探している */
	bool IsTrackingPresence() const { return mIsTrackingPresence; }

	PeekAction::Phase GetPeekPhase() const { return mPeek.GetPhase(); }

private:
	/**
	 * @brief 立ち止まって左右を見回し始める
	 * @param duration 見回しを続ける時間
	 */
	void BeginLookingAround(float duration);

	/**
	 * @brief 最後に見た位置へ向かい、着いたら見回してから巡回へ戻る
	 *
	 * 存在確率で居場所を推測できない場合の捜索。
	 * @param deltaTime 前フレームからの経過時間
	 */
	void UpdateLastKnownSearch(float deltaTime);

	/**
	 * @brief 存在確率の高い場所を順に確かめて回る
	 * @param deltaTime 前フレームからの経過時間
	 */
	void UpdatePresenceSearch(float deltaTime);

	/**
	 * @brief 存在確率から次の行き先を選び、移動を始める
	 *
	 * 経路を作れなかった場所は、この捜索の間は選ばないよう除外して選び直す。
	 * @return 行き先へ移動を始められた場合はtrue
	 */
	bool SelectNextTarget();

	/**
	 * @brief 今の行き先に、もうプレイヤーはいなさそうか調べる
	 * @return 行き先の存在確率が、最も高い場所に比べて十分低くなった場合はtrue
	 */
	bool IsTargetRuledOut() const;

	/**
	 * @brief 今向かっている目的地のノードを変え、EnemyAreaAwarenessのデバッグ表示にも同じノードを知らせる
	 *
	 * mTargetNodeの書き換えはすべてこの関数を通し、表示する目的地がステートの目的地とずれないようにする。
	 * @param nodeIndex 目的地のノードの番号。目的地が無い場合は-1
	 */
	void SetTargetNode(int nodeIndex);

	EnemyAIContext* mContext = nullptr;

	float mSearchDuration = 5.0f;			// 存在確率で推測できないとき、最終目撃地点へ到着してから見回す時間
	float mSearchTimer = 0.0f;				// 見回しを終えるまでの残り時間
	bool mIsLookingAround = false;			// 行き先へ到着し、見回し処理を開始しているか
	LookAroundMotion mLookAround;			// 着いた場所で左右を見回す首振り

	// 存在確率をたどる捜索の設定
	// 存在確率で選んだ場所へ着いてから見回す時間。確率の高い場所は次々に移るため、1か所を長く見回すより早く次へ向かう。
	float mPointLookDuration = 2.0f;
	// 存在確率をたどって探し続ける最長の時間。過ぎても見つからなければ諦めて巡回へ戻る。
	// 確率は時間の平方根で広がり、30秒後には1秒後の約5.5倍の範囲に薄まって、行き先を絞る手掛かりにならなくなる。
	float mMaxPresenceSearchTime = 30.0f;
	// 行き先を選ぶとき、確率を距離で割り引く目安（ワールド単位）。この距離だけ離れた場所は、確率が半分のすぐそばの場所と同じ評価になる。
	// AlphaSceneの敵の視界の距離と同じにし、視界1つ分も離れた場所へは、近くより明らかに確率が高い場合だけ向かわせる。
	float mTargetDistanceScale = 100.0f;
	// 行き先の存在確率が、最も高い場所のこの割合を下回ったら、そこにはいなさそうだとして選び直す。
	// 見通せた場所の確率は観測で0になるが、拡散で隣から少しずつ流れ込むため、0ちょうどかどうかでは判断しない。
	float mRuledOutPresenceRatio = 0.25f;
	// 行き先を見直す間隔。見直しには経路探索を伴うため毎フレームは行わない。
	// 視界の観測も1フレームに数本のレイで少しずつ進むため、これより細かく見直しても判断はほとんど変わらない。
	float mRetargetInterval = 0.5f;

	bool mIsTrackingPresence = false;		// 存在確率をたどって探しているか
	float mPresenceSearchTime = 0.0f;		// 存在確率をたどって探し始めてからの経過時間
	float mRetargetTimer = 0.0f;			// 次に行き先を見直すまでの残り時間
	int mTargetNode = -1;					// 今向かっている場所のノードの番号
	std::vector<int> mUnreachableNodes;		// 経路を作れなかったため、この捜索の間は行き先に選ばないノード

	// 行き先が家具の陰にあるとき、回り込む代わりに覗き込んで確かめる動き
	PeekAction mPeek;


	// プレイヤーを最後に視認したワールド座標
	DirectX::SimpleMath::Vector3 mSearchPosition = DirectX::SimpleMath::Vector3::Zero;
};

