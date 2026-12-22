#include "StateSearch.h"
#include "GameObject.h"
#include "EnemyAIBlackBoard.h"
#include "Enemy/EnemyMover.h"
#include "EnemyStateMachine.h"
#include "Transform.h"
#include "Enemy/EnemyAreaAwareness.h"

namespace
{
	// 1回の選び直しで経路を作ってみる行き先の数の上限。
	// 経路探索は重いため、作れない場所が続いても1フレームの処理が長くならないよう打ち切り、捜索を諦める。
	// グリッドは敵の位置から歩いてたどれるノードだけで作るため、作れない場所が何か所も続くことはほとんど無い。
	constexpr int MaxTargetAttempts = 4;
}

StateSearch::StateSearch(EnemyAIContext* context) : mContext(context), mPeek(context)
{
}

void StateSearch::EnterState()
{
	mSearchTimer = 0.0f;
	mIsLookingAround = false;
	mIsTrackingPresence = false;
	mPresenceSearchTime = 0.0f;
	mRetargetTimer = mRetargetInterval;
	SetTargetNode(-1);
	mUnreachableNodes.clear();
	mPeek.End();

	if (!mContext ||
		!mContext->enemyAIBlackBoard ||
		!mContext->enemyMover)
	{
		return;
	}

	mContext->enemyMover->SetMoveState(EnemyMoveState::Walk);

	// 存在確率で推測できていれば、最後に見た位置そのものより、見失った後に動けた先を探す。
	// 見失った時点で最後に見た位置が敵から見えていれば、そこにいないことは分かっており、確率もすでに消えている。
	if (mContext->areaAwareness && mContext->areaAwareness->GetMap().HasPresence())
	{
		mIsTrackingPresence = true;
		if (SelectNextTarget())
		{
			return;
		}

		// 確率のある場所へ1つも経路を作れない場合は、推測を使わない捜索に切り替える。
		mIsTrackingPresence = false;
	}

	//最後に見かけた場所に向かう
	mSearchPosition = mContext->enemyAIBlackBoard->mLastKnownPlayerPosition;
	mPeek.SetDestination(mSearchPosition);
}

void StateSearch::UpdateState(float deltaTime)
{
	if (!mContext || !mContext->CanUpdateMovingState())
	{
		return;
	}

	if (mIsTrackingPresence)
	{
		UpdatePresenceSearch(deltaTime);
		return;
	}

	UpdateLastKnownSearch(deltaTime);
}

void StateSearch::ExitState()
{
	if (mContext && mContext->enemyMover)
	{
		mContext->enemyMover->Stop();
	}

	mIsLookingAround = false;
	// 追跡などへ移った後も、捜索の目的地が表示に残らないよう外す。
	SetTargetNode(-1);
	// 覗き込みの途中でプレイヤーを見つけた場合などに、覗き込みのクリップが残らないようにする。
	mPeek.End();
}

void StateSearch::UpdateLastKnownSearch(float deltaTime)
{
	// 最後に見た位置の近くは覗き込んで確かめたので、見回さずに巡回へ戻る。
	if (mPeek.IsPeeking())
	{
		if (!mPeek.Update(deltaTime))
		{
			mContext->stateMachine->ChangeState(EnemyStateType::Patrol);
		}
		return;
	}

	// 経路探索失敗
	if (mContext->enemyMover->HasLostPath())
	{
		mContext->stateMachine->ChangeState(EnemyStateType::Idle);

		return;
	}

    // 最後に見た位置へ移動中
    if (!mContext->enemyMover->HasArrived())
    {
        return;
    }

	// 覗き場所の立ち位置に着いたら、見回す代わりに家具の向こうを覗き込む。
	if (mPeek.TryBeginAtStand())
	{
		return;
	}

	// 最終目撃地点へ到着したフレームから周囲の確認を始める
	if (!mIsLookingAround)
	{
		BeginLookingAround(mSearchDuration);
	}

	mSearchTimer -= deltaTime;
	mContext->enemyMover->LookAtDirection(mLookAround.Update(deltaTime));

	//首振り探索が終了したら状態遷移
	if (mSearchTimer <= 0.0f)
	{
		mContext->stateMachine->ChangeState(EnemyStateType::Patrol);
	}
}

void StateSearch::UpdatePresenceSearch(float deltaTime)
{
	mPresenceSearchTime += deltaTime;

	// 確率のある場所をすべて確かめて推測できなくなった場合は、もう手掛かりが無いため諦める。
	// 長く探し続けた場合も、確率が広く薄まって行き先を絞れないため諦める。
	if (!mContext->areaAwareness->GetMap().HasPresence() || mPresenceSearchTime >= mMaxPresenceSearchTime)
	{
		mContext->stateMachine->ChangeState(EnemyStateType::Patrol);
		return;
	}

	if (mPeek.IsPeeking())
	{
		// 覗き込みの間は行き先を選び直さない。途中で手を離して別の場所へ向かうと、動きが途切れて見えるため。
		if (mPeek.Update(deltaTime))
		{
			return;
		}
		// 覗き終えたら、行き先を確かめた場所として確率を消し、見回し終えたときと同じように次の場所を選ぶ。
		mContext->areaAwareness->MarkVisited(mTargetNode);
		if (!SelectNextTarget())
		{
			mContext->stateMachine->ChangeState(EnemyStateType::Patrol);
		}
		return;
	}

	if (mIsLookingAround)
	{
		mSearchTimer -= deltaTime;
		mContext->enemyMover->LookAtDirection(mLookAround.Update(deltaTime));

		// 見回している間に視界の観測で周りの確率が消えていくため、見回し終えてから次の行き先を選ぶ。
		if (mSearchTimer > 0.0f)
		{
			return;
		}

		mIsLookingAround = false;
		if (!SelectNextTarget())
		{
			mContext->stateMachine->ChangeState(EnemyStateType::Patrol);
		}
		return;
	}

	// 途中で経路を失った場所は、この捜索の間は選ばないようにして、別の場所へ向かう。
	if (mContext->enemyMover->HasLostPath())
	{
		mUnreachableNodes.push_back(mTargetNode);
		if (!SelectNextTarget())
		{
			mContext->stateMachine->ChangeState(EnemyStateType::Patrol);
		}
		return;
	}

	if (mContext->enemyMover->HasArrived())
	{
		// 覗き場所の立ち位置に着いたら、見回す代わりに覗き込む。行き先の確率は、覗き込んで確かめ終えてから消す。
		if (mPeek.TryBeginAtStand())
		{
			return;
		}

		// 視界の観測は背後や足元を調べないため、着いた場所の確率が残っていることがある。
		// 残ったままだと同じ場所を選び続けるため、行って確かめた場所として確率を消してから見回す。
		mContext->areaAwareness->MarkVisited(mTargetNode);
		BeginLookingAround(mPointLookDuration);
		return;
	}

	//mRetargetTimer経過ごとに選びなおし
	mRetargetTimer -= deltaTime;
	if (mRetargetTimer > 0.0f)
	{
		return;
	}
	mRetargetTimer = mRetargetInterval;

	// 向かう途中で行き先を見通せていれば、そこにいないことは分かったため、着くのを待たずに次の場所へ向かう。
	if (IsTargetRuledOut() && !SelectNextTarget())
	{
		mContext->stateMachine->ChangeState(EnemyStateType::Patrol);
	}
}

bool StateSearch::SelectNextTarget()
{
	EnemyAreaAwareness* areaAwareness = mContext->areaAwareness;
	for (int attempt = 0; attempt < MaxTargetAttempts; ++attempt)
	{
		//最も評価の高いノードを探す
		const int nodeIndex = areaAwareness->FindSearchTarget(mTargetDistanceScale, mUnreachableNodes);
		if (nodeIndex < 0)
		{
			SetTargetNode(-1);
			return false;
		}

		// 同じ場所がまだ最も有力なら、経路を引き直さずにそのまま向かい続ける。
		if (nodeIndex == mTargetNode && mContext->enemyMover->HasPath())
		{
			return true;
		}

		//別のノードが最も評価が高い場合そこを目的地にする
		SetTargetNode(nodeIndex);
		if (mPeek.SetDestination(areaAwareness->GetMap().GetNodes()[nodeIndex].position))
		{
			return true;
		}

		// 経路を作れない場所は、この捜索の間は選ばない。
		mUnreachableNodes.push_back(nodeIndex);
	}

	SetTargetNode(-1);
	return false;
}

void StateSearch::SetTargetNode(int nodeIndex)
{
	mTargetNode = nodeIndex;

	if (mContext && mContext->areaAwareness)
	{
		mContext->areaAwareness->SetTargetNode(nodeIndex);
	}
}

bool StateSearch::IsTargetRuledOut() const
{
	const AreaAwarenessMap& map = mContext->areaAwareness->GetMap();

	//行き先の番号が範囲外のとき（行き先が無い、グリッドが作り直されてノードが減ったなど）は、選び直すべきなので true
	if (mTargetNode < 0 || mTargetNode >= map.GetNodeCount())
	{
		return true;
	}
	//行き先の確率 ＜ 一番高い場所の確率 × mRuledOutPresenceRatioなら true（いなさそう）を返す
	return map.GetNodes()[mTargetNode].presence < map.GetPeakPresence() * mRuledOutPresenceRatio;
}

bool StateSearch::AcceptsInterrupt(EnemyInterrupt interrupt) const
{
	// 疑念度が最大になり、プレイヤーを再発見したら追跡へ戻る。
	// 捜索中に物が当たった場合や音を聞いた場合は、より新しい手掛かりであるそちらを優先して捜索を打ち切る。
	return true;
}

void StateSearch::BeginLookingAround(float duration)
{
	mIsLookingAround = true;
	mSearchTimer = duration;

	// 着いたときに向いていた方向を中心に、左右を見回す。
	GameObject* enemy = mContext->enemyMover->GetOwner();
	Transform* transform = enemy ? enemy->GetComponent<Transform>() : nullptr;
	mLookAround.Begin(transform ? transform->GetForward() : DirectX::SimpleMath::Vector3::Forward);
}
