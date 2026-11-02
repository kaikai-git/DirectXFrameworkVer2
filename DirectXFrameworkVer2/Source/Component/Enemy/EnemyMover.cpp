#include "EnemyMover.h"
#include "GameObject.h"
#include "Transform.h"
#include "NavMeshAgent.h"
#include "SoundEventSystem.h"
#include <algorithm>

/**
 * @brief 設定値と確認専用値を登録し、InspectorとJSONで定義を共有する
 * @param owner 所有するゲームオブジェクト
 * @param updateOrder 更新順序
 */
EnemyMover::EnemyMover(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
	// 設定値の表示と永続化を同じ定義にまとめ、親クラスのPropertyにも追加する。
	RegisterFloatProperty("WalkSpeed", "WalkSpeed", mEnemyWalkSpeed, 0.1f, 0.0f, 100.0f);
	RegisterFloatProperty("DashSpeed", "DashSpeed", mEnemyDashSpeed, 0.1f, 0.0f, 100.0f);
	RegisterFloatProperty("WalkFootstepInterval", "WalkFootstepInterval", mFootstepWalkInterval, 0.01f, 0.05f, 2.0f);
	RegisterFloatProperty("DashFootstepInterval", "DashFootstepInterval", mFootstepDashInterval, 0.01f, 0.05f, 2.0f);


}

void EnemyMover::StartRuntime()
{
	mNavMeshAgent = mOwner->GetComponent<NavMeshAgent>();
}

void EnemyMover::UpdateRuntime(float deltaTime)
{
	UpdateMoveState();
	UpdateFootStepSE(deltaTime);
	if (mNavMeshAgent)
	{
		LookAtDirection(mNavMeshAgent->GetMoveDirection());
	}
}



void EnemyMover::LookAtDirection(const Vector3& moveDirection)
{
	if (!mTransform)
	{
		return;
	}

	Vector3 direction = moveDirection;
	direction.y = 0.0f;

	if (direction.LengthSquared() <= 0.0001f)
	{
		return;
	}

	Vector3 currentPosition = mTransform->GetWorldPosition();

	Vector3 lookPosition = currentPosition + direction;

	mTransform->LookAt(lookPosition);
}

void EnemyMover::Stop()
{
	if (mNavMeshAgent)
	{
		mNavMeshAgent->Stop();
	}
}

bool EnemyMover::HasPath() const
{
	return mNavMeshAgent && mNavMeshAgent->HasPath();
}

bool EnemyMover::HasArrived() const
{
	return mNavMeshAgent && mNavMeshAgent->HasArrived();
}

void EnemyMover::UpdateFootStepSE(float deltaTime)
{
	if (!mTransform || !mNavMeshAgent || !mNavMeshAgent->HasPath() || mNavMeshAgent->GetMoveDirection().LengthSquared() <= 0.0001f)
	{
		//停止中は計測せず、次に移動したフレームですぐ最初の一歩を鳴らす
		mFootstepTimer = 0.0f;
		return;
	}

	mFootstepTimer -= deltaTime;
	if (mFootstepTimer > 0.0f)
	{
		return;
	}

	//足音を鳴らす
	SoundEmitRequest walkSound{};
	walkSound.position = mTransform->GetWorldPosition();
	walkSound.seLabel = mCurrentSeLabel;
	walkSound.source = mOwner;
	SoundEventSystem::GetInstance().Emit(walkSound);

	mFootstepTimer = mCurrentFootstepInterval;
}

/**
 * @brief 入力としゃがみ状態から現在の移動状態を決定する
 */
void EnemyMover::UpdateMoveState()
{

	switch (mCurrentMoveState)
	{
	case EnemyMoveState::Walk:
		mCurrentFootstepInterval = mFootstepWalkInterval;
		mCurrentSeLabel = SELabel::EnemyWalk;
		 mNavMeshAgent->SetMoveSpeed(mEnemyWalkSpeed);
		break;

	case EnemyMoveState::Dash:
		mCurrentFootstepInterval = mFootstepDashInterval;
		mCurrentSeLabel = SELabel::EnemyDash;
		mNavMeshAgent->SetMoveSpeed(mEnemyDashSpeed);
		break;

	default:
		mCurrentMoveState = EnemyMoveState::Walk;
		mCurrentFootstepInterval = mFootstepWalkInterval;
		mCurrentSeLabel = SELabel::EnemyWalk;
		mNavMeshAgent->SetMoveSpeed(mEnemyWalkSpeed);

		break;
	}
}

/**
 * @brief 目的地を指定する
 *
 * @param gameObject 目的地
 */
bool EnemyMover::SetDestination(GameObject* gameObject)
{
	if (!gameObject)
	{
		std::cerr << "EnemyMover: target is null." << std::endl;
		return false;
	}

	if (!mNavMeshAgent)
	{
		std::cerr << "EnemyMover: NavMeshAgent not found." << std::endl;
		return false;
	}

	mTargetTransform = gameObject->GetComponent<Transform>();
	if (!mTargetTransform)
	{
		std::cerr << "EnemyMover: target Transform not found." << std::endl;
		return false;
	}

	return mNavMeshAgent->SetDestination(mTargetTransform->GetWorldPosition());
}

bool EnemyMover::SetDestination(const DirectX::SimpleMath::Vector3& destination)
{
	if (!mNavMeshAgent)
	{
		std::cerr << "EnemyMover: NavMeshAgent not found." << std::endl;
		return false;
	}

	return mNavMeshAgent->SetDestination(destination);

}
