#include "StateSearch.h"
#include "GameObject.h"
#include "EnemyAIBlackBoard.h"
#include "Enemy/EnemyMover.h"
#include "EnemyStateMachine.h"
#include "Transform.h"
#include "Physics/MathUtility.h"
#include "Enemy/EnemyAreaAwareness.h"
#include <cmath>

namespace
{
	// 1回の選び直しで経路を作ってみる行き先の数の上限。
	// 経路探索は重いため、作れない場所が続いても1フレームの処理が長くならないよう打ち切り、捜索を諦める。
	// グリッドは敵の位置から歩いてたどれるノードだけで作るため、作れない場所が何か所も続くことはほとんど無い。
	constexpr int MaxTargetAttempts = 4;
}

StateSearch::StateSearch(EnemyAIContext* context) : mContext(context)
{
}

void StateSearch::EnterState()
{
	mSearchTimer = 0.0f;
	mLookElapsedTime = 0.0f;
	mIsLookingAround = false;
	mIsTrackingPresence = false;
	mPresenceSearchTime = 0.0f;
	mRetargetTimer = mRetargetInterval;
	mTargetNode = -1;
	mUnreachableNodes.clear();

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
	mContext->enemyMover->SetDestination(mSearchPosition);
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
	mTargetNode = -1;
}

void StateSearch::UpdateLastKnownSearch(float deltaTime)
{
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

	// 最終目撃地点へ到着したフレームから周囲の確認を始める
	if (!mIsLookingAround)
	{
		BeginLookingAround(mSearchDuration);
	}

	mSearchTimer -= deltaTime;
	UpdateLookDirection(deltaTime);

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

	if (mIsLookingAround)
	{
		mSearchTimer -= deltaTime;


		UpdateLookDirection(deltaTime);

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
		// 視界の観測は背後や足元を調べないため、着いた場所の確率が残っていることがある。
		// 残ったままだと同じ場所を選び続けるため、行って確かめた場所として確率を消してから見回す。
		mContext->areaAwareness->RuleOutNode(mTargetNode);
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
			mTargetNode = -1;
			return false;
		}

		// 同じ場所がまだ最も有力なら、経路を引き直さずにそのまま向かい続ける。
		if (nodeIndex == mTargetNode && mContext->enemyMover->HasPath())
		{
			return true;
		}

		//別のノードが最も評価が高い場合そこを目的地にする
		mTargetNode = nodeIndex;
		if (mContext->enemyMover->SetDestination(areaAwareness->GetMap().GetNodes()[nodeIndex].position))
		{
			return true;
		}

		// 経路を作れない場所は、この捜索の間は選ばない。
		mUnreachableNodes.push_back(nodeIndex);
	}

	mTargetNode = -1;
	return false;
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
	mLookElapsedTime = 0.0f;

	GameObject* enemy = mContext->enemyMover->GetOwner();
	Transform* transform = enemy ? enemy->GetComponent<Transform>() : nullptr;

	if (!transform)
	{
		return;
	}

	// 見回しの基準は水平な向きで持つ。真上・真下を向いていて水平の向きが定まらない場合は、既定の正面を基準にする。
	if (!MathUtility::TryGetHorizontalDirection(transform->GetForward(), mBaseLookDirection))
	{
		mBaseLookDirection = DirectX::SimpleMath::Vector3::Forward;
	}
}

void StateSearch::UpdateLookDirection(float deltaTime)
{
	mLookElapsedTime += deltaTime;

	// sin波により、正面 → 左 → 正面 → 右 → 正面を連続的に繰り返す
	const float phase = DirectX::XM_2PI * (mLookElapsedTime / mLookCycleDuration);
	const float angleDegrees = -std::sinf(phase) * mLookAngleDegrees;
	const float angle = DirectX::XMConvertToRadians(angleDegrees);	//度数法からラジアンへ変換

	const DirectX::SimpleMath::Matrix rotation = DirectX::SimpleMath::Matrix::CreateRotationY(angle);

	const DirectX::SimpleMath::Vector3 lookDirection = DirectX::SimpleMath::Vector3::TransformNormal(mBaseLookDirection, rotation);

	mContext->enemyMover->LookAtDirection(lookDirection);
}
