#include "Component.h"
#include "GameObject.h"
#include <imgui.h>

Component::Component(GameObject* owner, const int& updateOrder)
{
	mOwner = owner;
	mUpdateOrder = updateOrder;
}

Component::~Component()
{
	//mOwner->RemoveComponent(this);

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
	// ComponentごとにIDを分け、同じ表示名のPropertyが別の入力項目と衝突しないようにする。
	ImGui::SetNextItemOpen(true, ImGuiCond_Once);
	ImGui::PushID(this);

	if (ImGui::TreeNode(GetTypeName()))
	{
		mProperties.DrawDebug();

		ImGui::TreePop();
	}
	ImGui::PopID();

#endif // DEBUG

}

nlohmann::json Component::SaveComponent()
{
	nlohmann::json compJson = nlohmann::json::object();
	mProperties.Save(compJson);
	return compJson;
}

void Component::LoadComponent(const nlohmann::json& compJson)
{
	mProperties.Load(compJson);
}
