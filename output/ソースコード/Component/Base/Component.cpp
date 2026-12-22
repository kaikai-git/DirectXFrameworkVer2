#include "Component.h"
#include "GameObject.h"
#include <imgui.h>

/**
 * @brief 所有者の空間区分に応じたTransform参照を保持する
 * @param owner 所有するGameObject
 * @param updateOrder 更新順序
 * WorldではmTransform、UIではmRectTransformが有効となる。
 */
Component::Component(GameObject* owner, int updateOrder)
{
	mOwner = owner;
	mUpdateOrder = updateOrder;
	mTransform = mOwner->GetTransform();
	mRectTransform = mOwner->GetRectTransform();
}

Component::~Component()
{
	//mOwner->RemoveComponent(this);

}

void Component::StartRuntime()
{

}

void Component::UpdateRuntime()
{

}

void Component::UpdateUnscaled()
{
}

void Component::StartEditor()
{
}

void Component::UpdateEditor(float deltaTime)
{
	(void)deltaTime;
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
	// Component名の見出しはInspectorのCollapsingHeaderが描くため、ここでは見出しを付けずに項目だけを並べる。
	ImGui::PushID(this);
	mProperties.DrawDebug();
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
