#include "PatrolState.h"
#include "GameObject.h"
#include "EnemyAIBlackBoard.h"
#include "Enemy/EnemyMover.h"
#include "EnemyStateMachine.h"
#include "NavigationSystem.h"
#include "Transform.h"

PatrolState::PatrolState(EnemyAIContext* context) : context(context)
{

}

void PatrolState::EnterState()
{
	mArriveWaitTimer = mArriveWaitTime;

	if (!context ||
		!context->enemyAIBlackBoard ||
		!context->enemyMover ||
		!context->stateMachine)
	{
		return;
	}

	if (!TrySetNewPatrolPoint())
	{
		context->stateMachine->ChangeState(EnemyStateType::IDLE);
	}
	context->enemyMover->SetMoveState(EnemyMoveState::WALK);
}

void PatrolState::UpdateState(float deltaTime)
{

	if (!context ||
		!context->enemyAIBlackBoard ||
		!context->enemyMover ||
		!context->stateMachine)
	{
		return;
	}

	EnemyAIBlackBoard* blackboard = context->enemyAIBlackBoard;

	//疑念度が最大になり、プレイヤーを発見したらChase
	if (blackboard->IsPlayerDetected())
	{
		context->stateMachine->ChangeState(EnemyStateType::CHASE);
		return;
	}


	if (blackboard->canSeePlayer)
	{
		context->stateMachine->ChangeState(EnemyStateType::ALERT);
		return;
	}

	//音を聞いたらInvestigate
	if (blackboard->heardSound)
	{
		context->stateMachine->ChangeState(EnemyStateType::INVESTIGATE);

		return;
	}



	//経路が失われた場合は別の巡回地点を探す
	if (!context->enemyMover->HasPath() && !context->enemyMover->HasArrived())
	{
		if (!TrySetNewPatrolPoint())
		{
			context->stateMachine->ChangeState(EnemyStateType::IDLE);
		}
		return;
	}

	//現在の巡回地点へNavMesh移動
	if (!context->enemyMover->HasArrived())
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
		context->stateMachine->ChangeState(EnemyStateType::IDLE);
	}

}

void PatrolState::ExitState()
{
	if (context && context->enemyMover)
	{
		context->enemyMover->Stop();
	}
}

/**
 * @brief 指定回数次の目的地をセットする
 *
 */
bool PatrolState::TrySetNewPatrolPoint()
{
	if (!context || !context->enemyMover)
	{
		return false;
	}

	GameObject* enemy = context->enemyMover->GetOwner();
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

		if (!context->enemyMover->SetDestination(newPatrolPoint))
		{
			continue;
		}

		mPatrolPoint = newPatrolPoint;
		mArriveWaitTimer = mArriveWaitTime;
		return true;
	}

	return false;
}
