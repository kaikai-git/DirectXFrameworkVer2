#include "Collider.h"

#include "MeshRenderer.h"
#include "StaticMesh.h"

Collider::Collider(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{

}


void Collider::Start()
{
	MeshRenderer* meshRenderer = mOwner ? mOwner->GetComponent<MeshRenderer>() : nullptr;
	const std::shared_ptr<StaticMesh> staticMesh = meshRenderer ? meshRenderer->GetStaticMesh() : nullptr;
	if (!staticMesh || !staticMesh->GetBounds().IsValid())
	{
		return;
	}

	FitToMeshBounds(staticMesh->GetBounds());
}

void Collider::FitToMeshBounds(const MeshBounds& bounds)
{
	(void)bounds;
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
