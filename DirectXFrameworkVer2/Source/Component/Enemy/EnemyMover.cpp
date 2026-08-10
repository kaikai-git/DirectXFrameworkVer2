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

	SoundEventA footstep{};
	footstep.position = transform->GetWorldPosition();
	footstep.maxDistance = mFootstepMaxDistance;
	footstep.volume = mFootstepVolume;
	footstep.seLabel = SE_LABEL::WALK;
	footstep.type = SoundEventType::Footstep;

	SoundEventSystem::GetInstance().Emit(footstep);

	mFootstepTimer = (std::max)(mFootstepInterval, 0.05f);
}

void EnemyMover::LookAtForward()
{
	Vector3 enemyPosition = transform->GetWorldPosition();
	Vector3 targetPosition = targetTransform->GetWorldPosition();

	// 高さを敵と同じにして、Y軸回転だけに制限する
	targetPosition.y = enemyPosition.y;

	Vector3 direction = targetPosition - enemyPosition;

	// ほぼ同じ位置ではLookAtしない
	direction.y = 0.0f;

	if (direction.LengthSquared() > 0.0001f)
	{
		transform->LookAt(targetPosition);
	}
}



void EnemyMover::Move(float deltaTime)
{
	//一旦X軸方向に移動
	Vector3 pos = transform->GetLocalPosition();
	pos.x += enemyWalkSpeed * deltaTime;
	transform->SetLocalPosition(pos);
}

/**
 * @brief 目的地を指定する
 *
 * @param gameObject 目的地
 */
void EnemyMover::SetDestination(GameObject* gameObject)
{
	if (!gameObject)
	{
		std::cerr << "EnemyMover: target is null." << std::endl;
		return;
	}

	if (!navMeshAgent)
	{
		std::cerr << "EnemyMover: NavMeshAgent not found." << std::endl;
		return;
	}

	targetTransform = gameObject->GetComponent<Transform>();
	if (!targetTransform)
	{
		std::cerr << "EnemyMover: target Transform not found." << std::endl;
		return;
	}

	navMeshAgent->SetDestination(targetTransform->GetWorldPosition());
}

void EnemyMover::DebugComponent()
{
	ImGui::DragFloat("WalkSpeed", &enemyWalkSpeed, 0.1f, 0.0f, 100.0f);
	ImGui::DragFloat("Footstep Interval", &mFootstepInterval, 0.01f, 0.05f, 2.0f);
	ImGui::DragFloat("Footstep Max Distance", &mFootstepMaxDistance, 0.1f, 0.1f, 100.0f);
	ImGui::SliderFloat("Footstep Volume", &mFootstepVolume, 0.0f, 1.0f);

}

void EnemyMover::LoadComponent(const nlohmann::json& compJson)
{
	enemyWalkSpeed = compJson.value("WalkSpeed", enemyWalkSpeed);
	mFootstepInterval = compJson.value("FootstepInterval", mFootstepInterval);
	mFootstepMaxDistance = compJson.value("FootstepMaxDistance", mFootstepMaxDistance);
	mFootstepVolume = compJson.value("FootstepVolume", mFootstepVolume);

}

nlohmann::json EnemyMover::SaveComponent()
{
	nlohmann::json compJson;
	compJson["Type"] = componentName;
	compJson["WalkSpeed"] = enemyWalkSpeed;
	compJson["FootstepInterval"] = mFootstepInterval;
	compJson["FootstepMaxDistance"] = mFootstepMaxDistance;
	compJson["FootstepVolume"] = mFootstepVolume;

	return compJson;
}
