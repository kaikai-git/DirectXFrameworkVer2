#include "EnemyMover.h"
#include "GameObject.h"
#include "Transform.h"
#include "NavMeshAgent.h"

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

	transform->LookAt(targetTransform->GetLocalPosition());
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

}

void EnemyMover::LoadComponent(const nlohmann::json& compJson)
{
	enemyWalkSpeed = compJson.value("WalkSpeed", enemyWalkSpeed);

}

nlohmann::json EnemyMover::SaveComponent()
{
	nlohmann::json compJson;
	compJson["Type"] = componentName;
	compJson["WalkSpeed"] = enemyWalkSpeed;

	return compJson;
}
