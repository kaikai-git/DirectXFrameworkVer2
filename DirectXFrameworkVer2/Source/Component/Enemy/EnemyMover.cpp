#include "EnemyMover.h"
#include "GameObject.h"
#include "Transform.h"
#include "NavMeshAgent.h"
#include "Physics/Physics.h"
#include "SoundEventSystem.h"
#include <algorithm>

namespace
{
	// 床で鳴った音は基点が床へわずかに食い込むことがあり、その位置からでは床を見逃すため、この高さだけ上からレイを飛ばす。
	constexpr float RayStartHeight = 1.0f;
	// 音源の真下の床を探す距離の上限。高い天井で鳴った音でも真下の床まで届くよう、十分に長くとる。
	constexpr float MaximumFloorDistance = 500.0f;
}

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

	SoundEventSystem::GetInstance().EmitFootstepIfDue(
		mFootstepTimer,
		deltaTime,
		mCurrentFootstepInterval,
		mTransform->GetWorldPosition(),
		mCurrentSeLabel,
		mOwner);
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

bool EnemyMover::SetDestinationNear(const DirectX::SimpleMath::Vector3& position)
{
	if (!mNavMeshAgent)
	{
		std::cerr << "EnemyMover: NavMeshAgent not found." << std::endl;
		return false;
	}

	// 壁や天井で鳴った音の位置は床から大きく離れており、そのままではNavMeshの検索範囲に入らない。
	// 天井のすぐ上にある別の階の床へ吸着しないよう、音源の真下にある面を基準に経路を探す。
	const Physics::Ray floorRay{ position + Vector3::Up * RayStartHeight, Vector3::Down, MaximumFloorDistance };
	const Physics::RaycastHit floorHit = Physics::Raycast(floorRay, mOwner);

	// 真下に何も無い屋外などでは音源の位置のまま渡し、NavMesh側の広い検索へ任せる。
	const Vector3 target = floorHit.isHit ? floorRay.origin + floorRay.direction * floorHit.distance : position;
	return mNavMeshAgent->SetDestinationNear(target);
}
