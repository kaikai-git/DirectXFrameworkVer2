#pragma once
#include "EnemyAIContext.h"
#include "Enemy/EnemyPeekPlanner.h"
#include <SimpleMath.h>

class PeekPointComponent;

/**
 * @brief 行き先を家具越しに覗き込んで確かめる一連の動き（立ち位置へ歩く→向きを合わせる→覗き込みのクリップを再生する）
 *
 * 捜索と巡回は、どちらも「行き先を選んで歩き、着いたら見回して次へ進む」流れで動く。
 * 行き先が家具の陰にあるとき、回り込んで歩く代わりに家具に手をついて覗き込む部分を、両方のステートで共有するためにまとめる。
 * 行き先を確かめ終えたあと何をするか（確率や未確認度の更新、次の行き先選び）は、呼び出し側のステートが決める。
 * 敵がEnemyPeekPlannerを持たない場合は覗き込まず、行き先へそのまま向かう。
 */
class PeekAction
{
public:
	/** @brief 覗き込みの段階 */
	enum class Phase
	{
		None,		///< 覗き込まない。行き先そのものへ向かっているか、ステートが別のことをしている
		Approach,	///< 覗き場所の立ち位置へ歩いている
		Turn,		///< 立ち位置に着き、覗き込む向きへ体を回している
		Play		///< 覗き込みのクリップを再生している
	};

	explicit PeekAction(EnemyAIContext* context) : mContext(context) {}

	/**
	 * @brief 行き先へ移動を始める
	 *
	 * 行き先を確かめられる覗き場所があれば、行き先そのものではなく、その覗き場所の立ち位置へ向かう。
	 * 立ち位置へ経路を作れない場合は、行き先そのものへ向かう。
	 * 前の行き先の覗き込みは、行き先を選び直した時点で不要になるためやめる。
	 * @param destination 行き先（ワールド座標）
	 * @return 移動を始められた場合はtrue
	 */
	bool SetDestination(const DirectX::SimpleMath::Vector3& destination);

	/**
	 * @brief 覗き場所の立ち位置に着いたので、覗き込む向きへ体を回し始める
	 *
	 * 立ち位置は覗き場所の向きから逆算してあるため、その向きを向いてからクリップを始めないと、手が掌の点に届かない。
	 * 立ち位置へ向かっていない場合は何もしない。
	 * @return 体を回し始めた場合はtrue。呼び出し側は、着いたときの見回しなどを行わずに覗き込みを待つ
	 */
	bool TryBeginAtStand();

	/**
	 * @brief 体を回し終えたら覗き込みのクリップを始め、再生し終えるまで待つ
	 * @param deltaTime 前フレームからの経過時間
	 * @return 覗き込みを続けている場合はtrue。覗き終えた、または覗き場所が使えなくなって中止した場合はfalse
	 */
	bool Update(float deltaTime);

	/** @brief 覗き込みをやめ、EnemyAnimatorをステートの歩き・待機のクリップへ戻す */
	void End();

	Phase GetPhase() const { return mPhase; }
	/** @brief 覗き場所の立ち位置へ歩いている最中か */
	bool IsApproaching() const { return mPhase == Phase::Approach; }
	/** @brief 立ち位置に着いて、向きを合わせているか覗き込んでいる最中か。この間、ステートは行き先を選び直さない */
	bool IsPeeking() const { return mPhase == Phase::Turn || mPhase == Phase::Play; }

private:
	/**
	 * @brief 向かっている覗き場所が、まだ使えるか調べる
	 * @return 覗き場所が残っていて、家具が壊れていないなど使える場合はtrue
	 */
	bool IsPointUsable() const;

	EnemyAIContext* mContext = nullptr;
	Phase mPhase = Phase::None;					// 覗き込みの段階
	PeekPointComponent* mPoint = nullptr;		// 向かっている覗き場所。覗き込まない間はnullptr
	EnemyPeekPlanner::PeekPlan mPlan;			// 向かっている覗き場所の、立つ位置・向き・クリップ
	float mRemainingTime = 0.0f;				// 覗き込みのクリップを再生し終えるまでの残り時間
};
