#include "GameObjectReference.h"
#include "SceneManager.h"
#include <algorithm>
#include <imgui.h>

void GameObjectReference::Set(GameObject* gameObject)
{
	if (!gameObject)
	{
		Clear();
		return;
	}
	mUUID = gameObject->GetUUID();
}


/**
 * @brief 現在のシーンからUUIDに一致するGameObjectを取得する
 * @return 参照先が存在する場合はそのGameObject、存在しない場合はnullptr
 */
GameObject* GameObjectReference::Get() const
{
	if (mUUID.empty())
	{
		return nullptr;
	}

	Scene* currentScene = SceneManager::GetInstance().GetCurrentScene();
	if (!currentScene)
	{
		return nullptr;
	}

	return currentScene->FindGameObjectByUUID(mUUID);
}

void GameObjectReference::SetUUID(const std::string& uuid)
{
	mUUID = uuid;
}

void GameObjectReference::Clear()
{
	mUUID.clear();
}

/**
 * @brief GUIでオブジェクトを選択
 *
 * @param label
 * @return 
 */
bool GameObjectReference::DebugGUI(const char* label)
{
	if (!label)
	{
		return false;
	}

	bool changed = false;
	GameObject* selectedObject = Get();
	std::string previewName = "None";
	if (selectedObject)
	{
		previewName = selectedObject->GetName();
	}
	//対象ゲームオブジェクトが削除されていた場合
	else if (!mUUID.empty())
	{
		const std::string shortUUID = mUUID.substr(0, (std::min)(mUUID.size(), static_cast<size_t>(8)));
		previewName = "Missing [" + shortUUID + "]";
	}

	if (!ImGui::BeginCombo(label, previewName.c_str()))
	{
		return false;
	}

	if (ImGui::Selectable("None", mUUID.empty()))
	{
		Clear();
		changed = true;
	}

	Scene* currentScene = SceneManager::GetInstance().GetCurrentScene();
	if (currentScene)
	{
		for (GameObject* gameObject : currentScene->GetRawCurrentSceneGameObjects())
		{
			if (!gameObject)
			{
				continue;
			}

			ImGui::PushID(gameObject);
			const std::string uuid = gameObject->GetUUID();
			const std::string shortUUID = uuid.substr(0, (std::min)(uuid.size(), static_cast<size_t>(8)));
			const std::string displayName = gameObject->GetName() + " [" + shortUUID + "]";
			const bool isSelected = selectedObject == gameObject;

			if (ImGui::Selectable(displayName.c_str(), isSelected))
			{
				Set(gameObject);
				changed = true;
			}

			if (isSelected)
			{
				ImGui::SetItemDefaultFocus();
			}
			ImGui::PopID();
		}
	}

	ImGui::EndCombo();
	return changed;
}
