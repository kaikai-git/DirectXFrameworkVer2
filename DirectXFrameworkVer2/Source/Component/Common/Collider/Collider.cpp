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
	// Collider全体で共通する有効状態とデバッグ表示設定をここで読み込む。
	SetEnable(compJson.value("Enable", GetEnable()));
	SetDrawCollider(compJson.value("DrawCollider", GetDrawCollider()));
}



nlohmann::json Collider::SaveComponent()
{
	nlohmann::json compJson;
	compJson["Type"] = componentName;	//読み込み時にどのコンポーネントか判別するため
	compJson["Enable"] = GetEnable();
	compJson["DrawCollider"] = GetDrawCollider();


	return compJson;
}

void Collider::DebugComponent()
{
	
	
}
