#include "EnemyMover.h"
#include "GameObject.h"
#include "Transform.h"
#include "NavMeshAgent.h"
#include "SoundEventSystem.h"
#include <algorithm>

EnemyMover::EnemyMover(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
	componentName = "EnemyMover";

}

void EnemyMover::Start()
{
	transform = mOwner->GetComponent<Transform>();
	navMeshAgent = mOwner->GetComponent<NavMeshAgent>();
}

void EnemyMover::Update(float deltaTime)
{
	UpdateMoveState();
	UpdateFootStepSE(deltaTime);
	if (navMeshAgent)
	{
		LookAtDirection(navMeshAgent->GetMoveDirection());
	}
}



void EnemyMover::LookAtDirection(const Vector3& moveDirection)
{
	if (!transform)
	{
		return;
	}

	Vector3 direction = moveDirection;
	direction.y = 0.0f;

	if (direction.LengthSquared() <= 0.0001f)
	{
		return;
	}

	Vector3 currentPosition = transform->GetWorldPosition();

	Vector3 lookPosition = currentPosition + direction;

	transform->LookAt(lookPosition);
}

void EnemyMover::Stop()
{
	if (navMeshAgent)
	{
		navMeshAgent->Stop();
	}
}

bool EnemyMover::HasPath() const
{
	return navMeshAgent && navMeshAgent->HasPath();
}

bool EnemyMover::HasArrived() const
{
	return navMeshAgent && navMeshAgent->HasArrived();
}

void EnemyMover::UpdateFootStepSE(float deltaTime)
{
	mCurrentFootstepInterval -= deltaTime;
	if (mCurrentFootstepInterval > 0.0f)
	{
		return;
	}

	//足音を鳴らす
	SoundEmitRequest walkSound{};
	walkSound.position = transform->GetWorldPosition();
	walkSound.seLabel = currentSeLabel;
	walkSound.source = mOwner;
	SoundEventSystem::GetInstance().Emit(walkSound);

	mFootstepTimer = currentFootstepInterval;     //足音を鳴らした時は初期化してもどす
}

/**
 * @brief 入力としゃがみ状態から現在の移動状態を決定する
 */
void EnemyMover::UpdateMoveState()
{

	switch (currentMoveState)
	{
	case EnemyMoveState::WALK:
		currentMoveSpeed = enemyWalkSpeed;
		currentFootstepInterval = mFootstepWalkInterval;
		currentSeLabel = SE_LABEL::ENEMY_WALK;
		break;

	case EnemyMoveState::DASH:
		currentMoveSpeed = enemyDashSpeed;
		currentFootstepInterval = mFootstepDashInterval;
		currentSeLabel = SE_LABEL::ENEMY_DASH;
		break;

	default:
		currentMoveState = EnemyMoveState::WALK;
		currentMoveSpeed = enemyWalkSpeed;
		currentFootstepInterval = mFootstepWalkInterval;
		currentSeLabel = SE_LABEL::ENEMY_WALK;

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

	if (!navMeshAgent)
	{
		std::cerr << "EnemyMover: NavMeshAgent not found." << std::endl;
		return false;
	}

	targetTransform = gameObject->GetComponent<Transform>();
	if (!targetTransform)
	{
		std::cerr << "EnemyMover: target Transform not found." << std::endl;
		return false;
	}

	return navMeshAgent->SetDestination(targetTransform->GetWorldPosition());
}

bool EnemyMover::SetDestination(const DirectX::SimpleMath::Vector3& destination)
{
	if (!navMeshAgent)
	{
		std::cerr << "EnemyMover: NavMeshAgent not found." << std::endl;
		return false;
	}

	return navMeshAgent->SetDestination(destination);

}


void EnemyMover::DebugComponent()
{
	ImGui::DragFloat("WalkSpeed", &enemyWalkSpeed, 0.1f, 0.0f, 100.0f);
	ImGui::DragFloat("WalkFootstepInterval", &mFootstepWalkInterval, 0.01f, 0.05f, 2.0f);
	ImGui::DragFloat("DashFootstepInterval", &mFootstepDashInterval, 0.01f, 0.05f, 2.0f);

}

void EnemyMover::LoadComponent(const nlohmann::json& compJson)
{
	enemyWalkSpeed = compJson.value("WalkSpeed", enemyWalkSpeed);
	mFootstepWalkInterval = compJson.value("WalkFootstepInterval", mFootstepWalkInterval);
	mFootstepDashInterval = compJson.value("DashFootstepInterval", mFootstepDashInterval);

}

nlohmann::json EnemyMover::SaveComponent()
{
	nlohmann::json compJson;
	compJson["Type"] = componentName;
	compJson["WalkSpeed"] = enemyWalkSpeed;
	compJson["WalkFootstepInterval"] = mFootstepWalkInterval;
	compJson["DashFootstepInterval"] = mFootstepDashInterval;

	return compJson;
}
