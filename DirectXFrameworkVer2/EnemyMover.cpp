#include "EnemyMover.h"
#include "GameObject.h"
#include "Transform.h"


EnemyMover::EnemyMover(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
	componentName = "EnemyMover";

}

void EnemyMover::Start()
{
	transform = mOwner->GetComponent<Transform>();
}

void EnemyMover::Update(float deltaTime)
{
	Move(deltaTime);
}

void EnemyMover::Move(float deltaTime)
{
	//一旦X軸方向に移動
	Vector3 pos = transform->GetLocalPosition();
	pos.x += enemyWalkSpeed * deltaTime;
	transform->SetLocalPosition(pos);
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
