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
	mObject = gameObject;
	mUUID = gameObject->GetUUID();
}


/**
 * @brief UUIDから目的のゲームオブジェクトを取得する
 *
 * @return 
 */
bool GameObjectReference::Resolve()
{
	if (mUUID.empty())
	{
		mObject = nullptr;
		return false;
	}

	Scene* currentScene = SceneManager::GetInstance().GetCurrentScene();
	if (!currentScene)
	{
		mObject = nullptr;
		return false;
	}

	mObject = currentScene->FindGameObjectByUUID(mUUID);
	return mObject != nullptr;
}

/**
 * @brief 有効なポインタ化を確認して返却
 *
 * @return 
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
	mObject = nullptr;
}

void GameObjectReference::Clear()
{
	mUUID.clear();
	mObject = nullptr;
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
