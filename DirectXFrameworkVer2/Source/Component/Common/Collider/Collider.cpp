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
	nlohmann::json compJson;
	compJson["Type"] = componentName;	//読み込み時にどのコンポーネントか判別するため


	return compJson;
}

void Collider::DebugComponent()
{
	
	
}
