#include "Component.h"
#include "GameObject.h"
#include <imgui.h>
#include "Prefab/PrefabManager.h"

/**
 * @brief 所有者の空間区分に応じたTransform参照を保持する
 * @param owner 所有するGameObject
 * @param updateOrder 更新順序
 * WorldではmTransform、UIではmRectTransformが有効となる。
 */
Component::Component(GameObject* owner, const int& updateOrder)
{
	mOwner = owner;
	mUpdateOrder = updateOrder;
	mTransform = mOwner->GetTransform();
	mRectTransform = mOwner->GetRectTransform();
    // 値差分や通常Setterを監視せず、GUIの明示操作だけを派生更新とPrefab記録へ接続する。
	mProperties.SetEditorCallbacks(
		[this](const std::string& key)
		{
			const auto source = SceneManager::GetInstance().IsEditMode() ? PropertyUpdateSource::UserEdit : PropertyUpdateSource::Runtime;
            OnPropertiesApplied({ key }, source);
			PrefabManager::GetInstance().NotifyUserEdited(*this, key);
		},
		[this](const std::string& key) { return PrefabManager::GetInstance().CanEditProperty(*this, key); },
		[this](const std::string& key) { return PrefabManager::GetInstance().HasOverride(*this, key); });
}

void Component::InvokeAwake()
{
	if (mAwakened) return;
	mAwakened = true;
	Awake();
}

Component::~Component()
{
	//mOwner->RemoveComponent(this);

}

void Component::Awake()
{

}

void Component::StartRuntime()
{

}

void Component::UpdateRuntime(float deltaTime)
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
