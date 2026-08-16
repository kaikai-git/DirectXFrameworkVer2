#include "SearchState.h"
#include "GameObject.h"
#include "EnemyAIBlackBoard.h"
#include "Enemy/EnemyMover.h"
#include "EnemyStateMachine.h"
#include "Transform.h"

SearchState::SearchState(EnemyAIContext* context) : context(context)
{
}

void SearchState::EnterState()
{
	mSearchTimer = mSearchDuration;
	mLookTimer = 0.0f;
	mIsLookingAround = false;
	mLookRight = false;

	if (!context ||
		!context->enemyAIBlackBoard ||
		!context->enemyMover)
	{
		return;
	}

	//最後に見かけた場所に向かう
	mSearchPosition = context->enemyAIBlackBoard->lastKnownPlayerPosition;

	context->enemyMover->SetDestination(mSearchPosition);
}

void SearchState::UpdateState(float deltaTime)
{
	if (!context ||
		!context->enemyAIBlackBoard ||
		!context->enemyMover ||
		!context->stateMachine)
	{
		return;
	}

	EnemyAIBlackBoard* blackboard = context->enemyAIBlackBoard;

    // プレイヤーを再発見
    if (blackboard->canSeePlayer)
    {
        context->stateMachine->ChangeState(EnemyStateType::CHASE);
        return;
    }

    //// 捜索中に音を聞いた
    //if (blackboard->heardSound)
    //{
    //    context->stateMachine->ChangeState(EnemyStateType::INVESTIGATE);

    //    return;
    //}

	// 経路探索失敗
	if (!context->enemyMover->HasPath() && !context->enemyMover->HasArrived())
	{
		context->stateMachine->ChangeState(EnemyStateType::IDLE);

		return;
	}

    // 最後に見た位置へ移動中
    if (!context->enemyMover->HasArrived())
    {
        return;
    }

	// 最終目撃地点へ到着したフレームから周囲の確認を始める
	if (!mIsLookingAround)
	{
		BeginLookingAround();
	}

	mSearchTimer -= deltaTime;
	mLookTimer -= deltaTime;

	if (mLookTimer <= 0.0f)
	{
		UpdateLookDirection();
		mLookTimer = mLookInterval;
	}

	if (mSearchTimer <= 0.0f)
	{
		context->stateMachine->ChangeState(EnemyStateType::IDLE);
	}
}

void SearchState::ExitState()
{
	if (context && context->enemyMover)
	{
		context->enemyMover->Stop();
	}

	mIsLookingAround = false;
}

void SearchState::BeginLookingAround()
{
	mIsLookingAround = true;
	mSearchTimer = mSearchDuration;
	mLookTimer = 0.0f;

	GameObject* enemy = context->enemyMover->GetOwner();
	Transform* transform = enemy ? enemy->GetComponent<Transform>() : nullptr;

	if (!transform)
	{
		return;
	}

	mBaseLookDirection = transform->GetForward();
	mBaseLookDirection.y = 0.0f;

	if (mBaseLookDirection.LengthSquared() <= 0.0001f)
	{
		mBaseLookDirection = DirectX::SimpleMath::Vector3::Forward;
	}
	else
	{
		mBaseLookDirection.Normalize();
	}
}

void SearchState::UpdateLookDirection()
{
	const float angle = DirectX::XMConvertToRadians(mLookRight ? mLookAngleDegrees : -mLookAngleDegrees);

	const DirectX::SimpleMath::Matrix rotation = DirectX::SimpleMath::Matrix::CreateRotationY(angle);

	const DirectX::SimpleMath::Vector3 lookDirection = DirectX::SimpleMath::Vector3::TransformNormal(mBaseLookDirection, rotation);

	context->enemyMover->LookAtDirection(lookDirection);
	mLookRight = !mLookRight;
}
