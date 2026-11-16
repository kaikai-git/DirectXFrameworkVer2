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
 * @param label GUIに表示する項目名
 * @param filter 候補に出すGameObjectを絞り込む条件。空の場合は全てのGameObjectを出す
 * @return 参照先が変更された場合true
 */
bool GameObjectReference::DebugGUI(const char* label, const std::function<bool(const GameObject*)>& filter)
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

			// 巡回地点のように特定のComponentを持つGameObjectだけを選ばせたい項目では、条件に合わないものを一覧から外す。
			// すでに選ばれている参照先は条件に合わなくても上の表示名に出るので、設定の誤りには気付ける。
			if (filter && !filter(gameObject))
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

namespace GameObjectReferenceList
{
	void Load(const nlohmann::json& componentJson, const char* key, std::vector<GameObjectReference>& references)
	{
		// キーが無い古いデータや、Propertyだけの部分的な読み込みでは、現在の設定をそのまま残す。
		if (!componentJson.contains(key) || !componentJson[key].is_array())
		{
			return;
		}

		references.clear();
		for (const auto& uuidJson : componentJson[key])
		{
			GameObjectReference reference;
			// 読み込み時は参照先が未生成の場合があるため、使用時に解決するUUIDだけを保持する。
			// 文字列でない要素も空の参照として残し、巡回順のように並びが意味を持つリストで番号がずれないようにする。
			if (uuidJson.is_string())
			{
				reference.SetUUID(uuidJson.get<std::string>());
			}
			references.push_back(reference);
		}
	}

	void Save(nlohmann::json& componentJson, const char* key, const std::vector<GameObjectReference>& references)
	{
		nlohmann::json uuids = nlohmann::json::array();
		for (const GameObjectReference& reference : references)
		{
			uuids.push_back(reference.GetUUID());
		}
		componentJson[key] = uuids;
	}

	void DrawGUI(const char* label, std::vector<GameObjectReference>& references)
	{
		ImGui::PushID(label);
		ImGui::TextUnformatted(label);
		for (std::size_t index = 0; index < references.size(); ++index)
		{
			// 同じ見た目の選択欄と削除ボタンが並ぶため、要素ごとにIDを分ける。
			ImGui::PushID(static_cast<int>(index));
			references[index].DebugGUI("##Reference");
			ImGui::SameLine();
			const bool removeRequested = ImGui::Button("Remove");
			ImGui::PopID();

			// 削除で後続の要素が前へ詰まるため、このフレームの表示はここで打ち切る。
			if (removeRequested)
			{
				references.erase(references.begin() + static_cast<std::ptrdiff_t>(index));
				break;
			}
		}

		if (ImGui::Button("Add"))
		{
			references.emplace_back();
		}
		ImGui::PopID();
	}
}
