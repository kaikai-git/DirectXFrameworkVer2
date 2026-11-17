#include "StatePatrol.h"
#include "GameObject.h"
#include "EnemyAIBlackBoard.h"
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
}

StatePatrol::StatePatrol(EnemyAIContext* context) : mContext(context)
{

}

void StatePatrol::EnterState()
{
	mIsWaiting = false;
	mWaitTimer = 0.0f;
	mPathLossCount = 0;

	if (!mContext || !mContext->CanUpdateMovingState())
	{
		return;
	}

	mContext->enemyMover->SetMoveState(EnemyMoveState::Walk);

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

void StatePatrol::ExitState()
{
	// 目指していた地点の番号はPatrolRouteComponentに残るので、経路だけを捨てる。
	// 経路を残すと、追跡や調査のステートが自分の目的地を設定するまで巡回地点へ歩き続けてしまう。
	if (mContext && mContext->enemyMover)
	{
		mContext->enemyMover->Stop();
	}
}

bool StatePatrol::AcceptsInterrupt(EnemyInterrupt interrupt) const
{
	// 巡回中は周囲へ注意を払っているので、疑念度が最大になりプレイヤーを発見したら追跡、
	// 物が当たったら振り向き、音を聞いたら調査へ移る。
	return true;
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
