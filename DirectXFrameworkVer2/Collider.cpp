#include "Collider.h"

Collider::Collider(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{

}

void Collider::Start()
{
}

void Collider::Update(float deltaTime)
{

}

void Collider::Draw(Renderer* renderer)
{
}

void Collider::LoadComponent(const nlohmann::json& compJson)
{
}

nlohmann::json Collider::SaveComponent()
{
	return nlohmann::json();
}

void Collider::DebugComponent()
{

}
