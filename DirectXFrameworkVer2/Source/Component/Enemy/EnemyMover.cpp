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
	UpdateFootstepSound(deltaTime);

	if (navMeshAgent)
	{
		LookAtDirection(navMeshAgent->GetMoveDirection());
	}
}

void EnemyMover::UpdateFootstepSound(float deltaTime)
{
	if (!transform || !navMeshAgent || !navMeshAgent->HasPath())
	{
		// 次に移動を開始したフレームで、すぐ最初の一歩を鳴らす。
		mFootstepTimer = 0.0f;
		return;
	}

	mFootstepTimer -= deltaTime;
	if (mFootstepTimer > 0.0f)
	{
		return;
	}

	SoundEmitRequest footstep{};
	footstep.position = transform->GetWorldPosition();
	footstep.seLabel = SE_LABEL::WALK;
	footstep.source = mOwner;

	//SoundEventSystem::GetInstance().Emit(footstep);

	mFootstepTimer = (std::max)(mFootstepInterval, 0.05f);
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
	ImGui::DragFloat("Footstep Interval", &mFootstepInterval, 0.01f, 0.05f, 2.0f);

}

void EnemyMover::LoadComponent(const nlohmann::json& compJson)
{
	enemyWalkSpeed = compJson.value("WalkSpeed", enemyWalkSpeed);
	mFootstepInterval = compJson.value("FootstepInterval", mFootstepInterval);

}

nlohmann::json EnemyMover::SaveComponent()
{
	nlohmann::json compJson;
	compJson["Type"] = componentName;
	compJson["WalkSpeed"] = enemyWalkSpeed;
	compJson["FootstepInterval"] = mFootstepInterval;

	return compJson;
}
