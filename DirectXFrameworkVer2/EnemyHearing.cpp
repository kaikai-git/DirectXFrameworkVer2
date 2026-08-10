#include "EnemyHearing.h"

EnemyHearing::EnemyHearing(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
	componentName = "EnemyHearing";
}

void EnemyHearing::Start()
{
}

void EnemyHearing::Update(float deltaTime)
{
}

void EnemyHearing::DebugComponent()
{
}

void EnemyHearing::LoadComponent(const nlohmann::json& compJson)
{
}

nlohmann::json EnemyHearing::SaveComponent()
{
	nlohmann::json compJson;
	return compJson;
}
