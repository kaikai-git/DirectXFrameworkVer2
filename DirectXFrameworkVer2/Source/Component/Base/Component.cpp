#include "Component.h"
#include "GameObject.h"
#include "imgui.h"
Component::Component(GameObject* owner, const int& updateOrder)
{
	mOwner = owner;
	mUpdateOrder = updateOrder;
}

Component::~Component()
{
	//mOwner->RemoveComponent(this);
	//std::cout << componentName << "を削除しました" << std::endl;

}

void Component::Awake()
{

}

void Component::Start()
{

}


void Component::Update(float deltaTime)
{

}


void Component::Draw(Renderer* renderer)
{

}

void Component::DrawDebug(Renderer* renderer)
{

}


void Component::DebugComponent()
{
#ifdef _DEBUG
	//デバッグ表示するものがない場合はコンポーネント名だけ表示
	ImGui::SetNextItemOpen(true, ImGuiCond_Once);
	ImGui::PushID(this);

	if (ImGui::TreeNode(componentName.c_str()))
	{

		ImGui::TreePop();
	}
	ImGui::PopID();

#endif // DEBUG

}

nlohmann::json Component::SaveComponent()
{
	nlohmann::json compJson;
	

	return compJson; 
}

void Component::LoadComponent(const nlohmann::json& compJson)
{
}
