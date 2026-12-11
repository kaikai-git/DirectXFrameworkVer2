#include "StatePatrol.h"
#include "GameObject.h"
#include "EnemyAIBlackBoard.h"
#include "Enemy/EnemyAreaAwareness.h"
#include "Enemy/EnemyMover.h"
#include "Enemy/PatrolPointComponent.h"
#include "Enemy/PatrolRouteComponent.h"
#include "EnemyStateMachine.h"
#include "Transform.h"
#include <algorithm>
#include <cmath>

namespace
{
	// 地点までの水平距離がこれ以下なら、すでに到着しているとみなす。
	// 地点は床から浮かせて置かれることがあり、NavMesh上の到着位置と完全には一致しないため、少し余裕を持たせる。
	constexpr float AtPointHorizontalDistance = 1.0f;
	// 水平距離だけで判定すると、真上や真下の階にある地点にも到着していることになってしまう。
	// 敵の基点と地点の置かれる高さのずれは許しつつ、別の階を除ける高さの差に制限する。
	constexpr float AtPointVerticalDistance = 15.0f;

	// 1回の選び直しで経路を作ってみる行き先の数の上限。
	// 経路探索は重いため、作れない場所が続いても1フレームの処理が長くならないよう打ち切り、次の選び直しに回す。
	// グリッドは敵の位置から歩いてたどれるノードだけで作るため、作れない場所が何か所も続くことはほとんど無い。
	constexpr int MaxTargetAttempts = 4;
}

StatePatrol::StatePatrol(EnemyAIContext* context) : mContext(context), mPeek(context)
{

}

void StatePatrol::EnterState()
{
	mIsWaiting = false;
	mWaitTimer = 0.0f;
	mPathLossCount = 0;
	mIsUnseenPatrol = false;
	SetTargetNode(-1);
	mUnreachableNodes.clear();
	mPeek.End();

	if (!mContext || !mContext->CanUpdateMovingState())
	{
		return;
	}

	mContext->enemyMover->SetMoveState(EnemyMoveState::Walk);

	mIsUnseenPatrol = mContext->areaAwareness && mContext->areaAwareness->IsUnseenPatrolEnabled();
	if (mIsUnseenPatrol)
	{
		// 中断から復帰した場合は、中断している間に見た場所の分だけ未確認度が変わっているため、改めて行き先を選ぶ。
		// Play開始直後でグリッドがまだ無いなどで選べなくても、待機へは移らずUpdateUnseenPatrolで選び直し続ける。
		SelectUnseenTarget();
		return;
	}

	// 中断から復帰した場合も、PatrolRouteComponentに残っている番号の地点から再開する。
	// 中断時のExitStateでStopして経路を捨てているため、ここで同じ地点への経路を作り直す。
	if (!TryMoveToUsablePoint())
	{
		mContext->stateMachine->ChangeState(EnemyStateType::Idle);
	}
}

void StatePatrol::UpdateState(float deltaTime)
{

	if (!mContext || !mContext->CanUpdateMovingState())
	{
		return;
	}

	EnemyAIBlackBoard* blackboard = mContext->enemyAIBlackBoard;

	// 発見・接触・物音による遷移は、EnemyStateMachineが割り込みとして先に処理する。
	// 姿が見えただけで発見に至っていない場合の警戒は、巡回中だけの反応なのでここで扱う。
	if (blackboard->mCanSeePlayer)
	{
		mContext->stateMachine->ChangeState(EnemyStateType::Alert);
		return;
	}

	if (mIsUnseenPatrol)
	{
		UpdateUnseenPatrol(deltaTime);
		return;
	}

	UpdateRoutePatrol(deltaTime);
}

void StatePatrol::ExitState()
{
	// 目指していた地点の番号はPatrolRouteComponentに残るので、経路だけを捨てる。
	// 未確認度で巡回している場合も、復帰したときに行き先を選び直すため、経路を捨てるだけでよい。
	// 経路を残すと、追跡や調査のステートが自分の目的地を設定するまで巡回地点へ歩き続けてしまう。
	if (mContext && mContext->enemyMover)
	{
		mContext->enemyMover->Stop();
	}
	// 覗き込みの途中で姿が見えて警戒へ移った場合などに、覗き込みのクリップが残らないようにする。
	mPeek.End();

	// 警戒や追跡へ移った後も、巡回の目的地が表示に残らないよう外す。
	// 復帰したときはEnterStateで行き先を選び直すため、ここで外しても巡回の続きには影響しない。
	SetTargetNode(-1);
}

bool StatePatrol::AcceptsInterrupt(EnemyInterrupt interrupt) const
{
	// 巡回中は周囲へ注意を払っているので、疑念度が最大になりプレイヤーを発見したら追跡、
	// 物が当たったら振り向き、音を聞いたら調査へ移る。
	return true;
}

void StatePatrol::UpdateRoutePatrol(float deltaTime)
{
	PatrolRouteComponent* route = mContext->patrolRoute;
	if (!route)
	{
		mContext->stateMachine->ChangeState(EnemyStateType::Idle);
		return;
	}

	if (!mIsWaiting)
	{
		//経路が失われた場合は、その地点をあきらめて次の巡回地点へ向かう
		if (mContext->enemyMover->HasLostPath())
		{
			++mPathLossCount;
			route->Advance();
			// 経路を作れても毎回すぐに失う状況では、次の地点へ進み続けても同じことを永久に繰り返す。
			// 全ての地点を一巡する回数だけ続けて失ったら、巡回できないと判断して待機へ移る。
			if (mPathLossCount >= route->GetPointCount() || !TryMoveToUsablePoint())
			{
				mContext->stateMachine->ChangeState(EnemyStateType::Idle);
			}
			return;
		}

		//現在の巡回地点へNavMesh移動
		if (!mContext->enemyMover->HasArrived())
		{
			return;
		}

		const PatrolPointComponent* point = route->GetCurrentPoint();
		// 移動している間に地点が削除または無効化された場合は、待機時間を読めないので、待たずに次の地点へ向かう。
		if (!point)
		{
			route->Advance();
			if (!TryMoveToUsablePoint())
			{
				mContext->stateMachine->ChangeState(EnemyStateType::Idle);
			}
			return;
		}

		//到着したら少し待機
		BeginWaiting(*point);
		return;
	}

	mWaitTimer -= deltaTime;

	//指定時間経過したら新しい目的地を指定
	if (mWaitTimer > 0.0f)
	{
		return;
	}

	route->Advance();
	if (!TryMoveToUsablePoint())
	{
		mContext->stateMachine->ChangeState(EnemyStateType::Idle);
	}
}

void StatePatrol::UpdateUnseenPatrol(float deltaTime)
{
	if (mPeek.IsPeeking())
	{
		// 覗き込みの間は行き先を選び直さない。途中で手を離して別の場所へ向かうと、動きが途切れて見えるため。
		if (mPeek.Update(deltaTime))
		{
			return;
		}
		// 覗き終えたら、着いて見回し終えたときと同じく、行き先を見た場所として未確認度を0に戻し、次の場所を選ぶ。
		// 覗き込みで家具の向こうを見ているため、さらに見回す必要は無い。
		mContext->areaAwareness->MarkVisited(mTargetNode);
		mUnreachableNodes.clear();
		SelectUnseenTarget();
		return;
	}

	if (mIsWaiting)
	{
		mWaitTimer -= deltaTime;
		mContext->enemyMover->LookAtDirection(mLookAround.Update(deltaTime));

		// 見回している間に視界の観測で周りの未確認度が0に戻るため、見回し終えてから次の行き先を選ぶ。
		if (mWaitTimer > 0.0f)
		{
			return;
		}

		mIsWaiting = false;
		SelectUnseenTarget();
		return;
	}

	// Play開始直後でグリッドがまだ無い場合や、行ける場所が見つからなかった場合は、立ち止まったまま一定間隔で選び直す。
	// 待機ステートへ移ると、自分からは巡回へ戻らないため。
	if (mTargetNode < 0)
	{
		mRetargetTimer -= deltaTime;
		if (mRetargetTimer > 0.0f)
		{
			return;
		}

		SelectUnseenTarget();
		return;
	}

	// 途中で経路を失った場所は、次にどこかへ着くまで選ばないようにして、別の場所へ向かう。
	if (mContext->enemyMover->HasLostPath())
	{
		mUnreachableNodes.push_back(mTargetNode);
		SelectUnseenTarget();
		return;
	}

	if (mContext->enemyMover->HasArrived())
	{
		// 覗き場所の立ち位置に着いたら、見回す代わりに覗き込む。行き先の未確認度は、覗き込んで見終えてから0に戻す。
		if (mPeek.TryBeginAtStand())
		{
			return;
		}

		// 視界の観測は足元や背後を調べないため、着いた場所の未確認度が残っていることがある。
		// 残ったままだと同じ場所を選び直してしまうため、行って見た場所として0に戻してから見回す。
		mContext->areaAwareness->MarkVisited(mTargetNode);

		// 立つ場所が変わると、経路を作れる場所も変わる。作れなかった場所を候補へ戻し、新しい場所から試し直す。
		mUnreachableNodes.clear();
		BeginLookingAround();
		return;
	}

	mRetargetTimer -= deltaTime;
	if (mRetargetTimer > 0.0f)
	{
		return;
	}
	mRetargetTimer = mRetargetInterval;

	// 向かう途中で行き先が見えれば、見に行く目的は果たしたため、着くのを待たずに次の場所へ向かう。
	if (IsTargetSeen())
	{
		SelectUnseenTarget();
	}
}

void StatePatrol::SelectUnseenTarget()
{
	// 選べた場合は次に行き先が見えたかを確かめるまで、選べなかった場合は次に選び直すまでの間隔を空ける。
	mRetargetTimer = mRetargetInterval;

	EnemyAreaAwareness* areaAwareness = mContext->areaAwareness;
	for (int attempt = 0; attempt < MaxTargetAttempts; ++attempt)
	{
		const int nodeIndex = areaAwareness->FindPatrolTarget(mTargetDistanceScale, mMinTargetDistance, mUnreachableNodes);

		// グリッドがまだ無い場合や、条件に合う場所が残っていない場合は、これ以上試しても見つからない。
		if (nodeIndex < 0)
		{
			break;
		}

		const AreaAwarenessMap::Node& node = areaAwareness->GetMap().GetNodes()[nodeIndex];
		if (mPeek.SetDestination(node.position))
		{
			SetTargetNode(nodeIndex);
			mTargetUnseen = node.unseen;
			return;
		}

		// 経路を作れない場所は、次にどこかへ着くまで選ばない。
		mUnreachableNodes.push_back(nodeIndex);
	}

	// 行き先が無いまま古い行き先へ歩き続けないよう止まり、次の選び直しを待つ。
	// 除外した場所も、NavMeshの作り直しなどで行けるようになる場合があるため、次の選び直しでは候補に戻す。
	SetTargetNode(-1);
	mUnreachableNodes.clear();
	mPeek.End();
	mContext->enemyMover->Stop();
}

void StatePatrol::SetTargetNode(int nodeIndex)
{
	mTargetNode = nodeIndex;

	// 巡回地点を回る場合はEnemyAreaAwarenessが無いこともあるため、その場合はステートの値だけを変える。
	if (mContext && mContext->areaAwareness)
	{
		mContext->areaAwareness->SetTargetNode(nodeIndex);
	}
}

bool StatePatrol::IsTargetSeen() const
{
	const AreaAwarenessMap& map = mContext->areaAwareness->GetMap();

	// グリッドが作り直されて行き先の番号が無くなった場合も、選び直す必要がある。
	if (mTargetNode < 0 || mTargetNode >= map.GetNodeCount())
	{
		return true;
	}

	return map.GetNodes()[mTargetNode].unseen < mTargetUnseen;
}

void StatePatrol::BeginLookingAround()
{
	mIsWaiting = true;
	// 左右を1回ずつ見れば、着くまでに見えていなかった両脇を確かめられるため、見回しの1周期だけ見回す。
	mWaitTimer = mLookAround.GetCycleDuration();

	// 着いたときに向いていた方向を中心に、左右を見回す。
	GameObject* enemy = mContext->enemyMover->GetOwner();
	Transform* transform = enemy ? enemy->GetComponent<Transform>() : nullptr;
	mLookAround.Begin(transform ? transform->GetForward() : DirectX::SimpleMath::Vector3::Forward);
}

bool StatePatrol::TryMoveToUsablePoint()
{
	if (!mContext || !mContext->enemyMover || !mContext->patrolRoute)
	{
		return false;
	}

	PatrolRouteComponent* route = mContext->patrolRoute;
	const std::size_t pointCount = route->GetPointCount();

	// 使えない地点を飛ばしながら探す。全ての地点を1回ずつ試したら打ち切り、
	// 使える地点が無いまま同じ地点の経路探索を繰り返し続けないようにする。
	for (std::size_t attempt = 0; attempt < pointCount; ++attempt)
	{
		const PatrolPointComponent* point = route->GetCurrentPoint();
		if (point)
		{
			// 地点が1つだけの経路や、待機中に中断されて戻ってきた場合は、すでにその地点に居る。
			// 自分の居る場所への経路探索は行わず、そのまま待機を始める。
			if (IsAtPoint(*point))
			{
				BeginWaiting(*point);
				return true;
			}

			// NavMeshの外にある地点や、そこまでの経路が無い地点ではfalseが返るので、次の地点を試す。
			if (mContext->enemyMover->SetDestination(point->GetPosition()))
			{
				mIsWaiting = false;
				return true;
			}
		}

		route->Advance();
	}

	return false;
}

bool StatePatrol::IsAtPoint(const PatrolPointComponent& point) const
{
	GameObject* enemy = mContext->enemyMover->GetOwner();
	Transform* transform = enemy ? enemy->GetComponent<Transform>() : nullptr;
	if (!transform)
	{
		return false;
	}

	const DirectX::SimpleMath::Vector3 toPoint = point.GetPosition() - transform->GetWorldPosition();
	// 高さの差を除いた水平距離で比べる。地点が床から浮いていても、同じ場所に立っていれば到着とみなすため。
	const float horizontalDistanceSquared = toPoint.x * toPoint.x + toPoint.z * toPoint.z;
	return horizontalDistanceSquared <= AtPointHorizontalDistance * AtPointHorizontalDistance &&
		std::fabs(toPoint.y) <= AtPointVerticalDistance;
}

void StatePatrol::BeginWaiting(const PatrolPointComponent& point)
{
	mIsWaiting = true;
	// 到着できたので、経路を続けて失った回数を数え直す。
	mPathLossCount = 0;
	// 負の値が設定されていても、待たずに次へ進むだけにする。
	mWaitTimer = (std::max)(point.GetWaitTime(), 0.0f);
	// 待っている間は地点のTransformが向いている方向を見せ、見張る向きをシーン上の配置で決められるようにする。
	mContext->enemyMover->LookAtDirection(point.GetFacingDirection());
}
