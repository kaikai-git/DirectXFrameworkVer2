#include "SearchState.h"
#include "GameObject.h"
#include "EnemyAIBlackBoard.h"
#include "Enemy/EnemyMover.h"
#include "EnemyStateMachine.h"
#include "Transform.h"
#include <cmath>

SearchState::SearchState(EnemyAIContext* context) : mContext(context)
{
}

void SearchState::EnterState()
{
	mSearchTimer = mSearchDuration;
	mLookElapsedTime = 0.0f;
	mIsLookingAround = false;

	if (!mContext ||
		!mContext->enemyAIBlackBoard ||
		!mContext->enemyMover)
	{
		return;
	}

	//最後に見かけた場所に向かう
	mSearchPosition = mContext->enemyAIBlackBoard->mLastKnownPlayerPosition;

	mContext->enemyMover->SetDestination(mSearchPosition);
	mContext->enemyMover->SetMoveState(EnemyMoveState::Walk);

}

void SearchState::UpdateState(float deltaTime)
{
	if (!mContext ||
		!mContext->enemyAIBlackBoard ||
		!mContext->enemyMover ||
		!mContext->stateMachine)
	{
		return;
	}

	EnemyAIBlackBoard* blackboard = mContext->enemyAIBlackBoard;

    // 疑念度が最大になり、プレイヤーを再発見
    if (blackboard->IsPlayerDetected())
    {
        mContext->stateMachine->ChangeState(EnemyStateType::Chase);
        return;
    }

    //// 捜索中に音を聞いた
    if (blackboard->mHeardSound)
    {
        mContext->stateMachine->ChangeState(EnemyStateType::Investigate);

        return;
    }

	// 経路探索失敗
	if (!mContext->enemyMover->HasPath() && !mContext->enemyMover->HasArrived())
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
		BeginLookingAround();
	}

	mSearchTimer -= deltaTime;
	UpdateLookDirection(deltaTime);

	//首振り探索が終了したら状態遷移
	if (mSearchTimer <= 0.0f)
	{
		mContext->stateMachine->ChangeState(EnemyStateType::Patrol);
	}
}

void SearchState::ExitState()
{
	if (mContext && mContext->enemyMover)
	{
		mContext->enemyMover->Stop();
	}

	mIsLookingAround = false;
}

void SearchState::BeginLookingAround()
{
	mIsLookingAround = true;
	mSearchTimer = mSearchDuration;
	mLookElapsedTime = 0.0f;

	GameObject* enemy = mContext->enemyMover->GetOwner();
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

void SearchState::UpdateLookDirection(float deltaTime)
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
