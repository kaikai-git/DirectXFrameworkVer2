#include "StatePatrol.h"
#include "GameObject.h"
#include "EnemyAIBlackBoard.h"
#include "Enemy/EnemyMover.h"
#include "EnemyStateMachine.h"
#include "NavigationSystem.h"
#include "Transform.h"

StatePatrol::StatePatrol(EnemyAIContext* context) : mContext(context)
{

}

void StatePatrol::EnterState()
{
	mArriveWaitTimer = mArriveWaitTime;

	if (!mContext || !mContext->CanUpdateMovingState())
	{
		return;
	}

	if (!TrySetNewPatrolPoint())
	{
		mContext->stateMachine->ChangeState(EnemyStateType::Idle);
	}
	mContext->enemyMover->SetMoveState(EnemyMoveState::Walk);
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

	//経路が失われた場合は別の巡回地点を探す
	if (mContext->enemyMover->HasLostPath())
	{
		if (!TrySetNewPatrolPoint())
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

	//到着したら少し待機
	mArriveWaitTimer -= deltaTime;
	
	//指定時間経過したら新しい目的地を指定
	if (mArriveWaitTimer > 0.0f)
	{
		return;
	}

	if (!TrySetNewPatrolPoint())
	{
		mContext->stateMachine->ChangeState(EnemyStateType::Idle);
	}

}

void StatePatrol::ExitState()
{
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

/**
 * @brief 指定回数次の目的地をセットする
 *
 */
bool StatePatrol::TrySetNewPatrolPoint()
{
	if (!mContext || !mContext->enemyMover)
	{
		return false;
	}

	GameObject* enemy = mContext->enemyMover->GetOwner();
	Transform* transform = enemy ? enemy->GetComponent<Transform>() : nullptr;
	if (!transform)
	{
		return false;
	}

	const DirectX::SimpleMath::Vector3 currentPosition = transform->GetWorldPosition();

	for (int currentTry = 0; currentTry < mTrySetNewPatrolPointCount; ++currentTry)
	{
		DirectX::SimpleMath::Vector3 newPatrolPoint;

		if (!NavigationSystem::GetInstance().FindRandomPointAround(
			currentPosition,
			mPatrolRadius,
			newPatrolPoint))
		{
			continue;
		}

		//ほぼ同じ場所は巡回地点として使用しない
		if ((newPatrolPoint - currentPosition).LengthSquared() < 1.0f)
		{
			continue;
		}

		if (!mContext->enemyMover->SetDestination(newPatrolPoint))
		{
			continue;
		}

		mPatrolPoint = newPatrolPoint;
		mArriveWaitTimer = mArriveWaitTime;
		return true;
	}

	return false;
}
