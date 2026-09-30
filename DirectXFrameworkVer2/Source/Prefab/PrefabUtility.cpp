#include "PrefabUtility.h"

#include "GameObject.h"
#include "SceneManager.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <unordered_set>

namespace
{
	const std::filesystem::path prefabDirectory = std::filesystem::path("Json") / "Prefabs";
	const std::string prefabExtension = ".prefab.json";

	/**
	 * @brief 子孫を親より後に集め、生成時のルート位置を保つ
	 * @param object 現在のGameObject
	 * @param hierarchy 収集先
	 */
	void CollectHierarchy(GameObject* object, std::vector<GameObject*>& hierarchy)
	{
		hierarchy.push_back(object);
		for (GameObject* child : object->GetChildren()) CollectHierarchy(child, hierarchy);
	}

	/**
	 * @brief 別シーンでは意味を持たない階層外のUUID参照を消す
	 * @param value 検査するJSON値
	 * @param key 値が属するJSONキー
	 * @param localIds プレハブ階層内のUUID集合
	 * @param scene 現在のシーン
	 */
	void ClearExternalReferences(nlohmann::json& value, const std::string& key,
		const std::unordered_set<std::string>& localIds, Scene* scene)
	{
		if (value.is_object())
		{
			for (auto it = value.begin(); it != value.end(); ++it)
				ClearExternalReferences(it.value(), it.key(), localIds, scene);
		}
		else if (value.is_array())
		{
			for (auto& element : value) ClearExternalReferences(element, key, localIds, scene);
		}
		else if (value.is_string() && scene)
		{
			const std::string uuid = value.get<std::string>();
			if (localIds.contains(uuid)) return;
			if (GameObject* target = scene->FindGameObjectByUUID(uuid))
			{
				std::cerr << "PrefabUtility: 外部参照を削除: " << key << " -> " << target->GetName() << '\n';
				value = "";
			}
		}
	}

	/**
	 * @brief 保存名がプレハブ専用ディレクトリの外を指さないか確認する
	 * @param name 拡張子を除いた名前
	 * @return 保存名として使用できる場合true
	 */
	bool IsValidName(const std::string& name)
	{
		return !name.empty() && name != "." && name != ".." && name.find_first_of("\\/:") == std::string::npos;
	}
}

namespace PrefabUtility
{
	void ReplaceStringsInJson(nlohmann::json& json, const std::unordered_map<std::string, std::string>& replaceMap)
	{
		if (json.is_object() || json.is_array())
		{
			for (auto& value : json) ReplaceStringsInJson(value, replaceMap);
		}
		else if (json.is_string())
		{
			const auto found = replaceMap.find(json.get<std::string>());
			if (found != replaceMap.end()) json = found->second;
		}
	}

	GameObject* InstantiateWithUuidMap(const nlohmann::json& prefabJson,
		const std::unordered_map<std::string, std::string>& localToScene)
	{
		Scene* scene = SceneManager::GetInstance().GetCurrentScene();
		if (!scene || !prefabJson.is_object() || !prefabJson.contains("Objects") ||
			!prefabJson["Objects"].is_array() || prefabJson["Objects"].empty()) return nullptr;

		// 不正なデータで途中までシーンへ追加しないよう、生成前に全件を確認する。
		std::unordered_set<std::string> localIds;
		for (const auto& object : prefabJson["Objects"])
		{
			if (!object.is_object() || !object.contains("Uuid") || !object["Uuid"].is_string() ||
				!object.contains("Name") || !object["Name"].is_string() ||
				!object.contains("Components") || !object["Components"].is_array()) return nullptr;
			const std::string localId = object["Uuid"].get<std::string>();
			const auto found = localToScene.find(localId);
			if (localId.empty() || !localIds.insert(localId).second ||
				found == localToScene.end() || found->second.empty()) return nullptr;
			for (const auto& component : object["Components"])
				if (!component.is_object() || !component.contains("Type") || !component["Type"].is_string()) return nullptr;
		}

		// UUIDを参照元・参照先の両方で付け替え、同じインスタンス内の関係を保つ。
		nlohmann::json sceneJson = prefabJson;
		ReplaceStringsInJson(sceneJson, localToScene);
		GameObject* root = nullptr;
		for (const auto& object : sceneJson["Objects"])
		{
			GameObject* created = scene->LoadGameObjectFromJson(object);
			if (!root) root = created;
		}
		return root;
	}

	nlohmann::json BuildPrefabJson(GameObject* root)
	{
		if (!root) return {};
		std::vector<GameObject*> hierarchy;
		CollectHierarchy(root, hierarchy);
		std::unordered_set<std::string> localIds;
		nlohmann::json prefabJson = { { "Objects", nlohmann::json::array() } };
		for (GameObject* object : hierarchy)
		{
			localIds.insert(object->GetUUID());
			prefabJson["Objects"].push_back(object->SaveGameObject());
		}

		ClearExternalReferences(prefabJson, "", localIds, SceneManager::GetInstance().GetCurrentScene());
		// ルートの親だけはプレハブの外にあるため、別シーンではトップレベルへ配置する。
		for (auto& component : prefabJson["Objects"][0]["Components"])
		{
			if ((component.value("Type", "") == "Transform" || component.value("Type", "") == "RectTransform") &&
				component.contains("ParentUUID"))
				component["ParentUUID"] = "";
		}
		return prefabJson;
	}

	GameObject* InstantiatePrefabJson(const nlohmann::json& prefabJson)
	{
		if (!prefabJson.is_object() || !prefabJson.contains("Objects") ||
			!prefabJson["Objects"].is_array() || prefabJson["Objects"].empty()) return nullptr;
		std::unordered_map<std::string, std::string> localToScene;
		for (const auto& object : prefabJson["Objects"])
		{
			if (!object.is_object() || !object.contains("Uuid") || !object["Uuid"].is_string()) return nullptr;
			const std::string localId = object["Uuid"].get<std::string>();
			if (localId.empty() || !localToScene.emplace(localId, GameObject::GenerateUUID()).second) return nullptr;
		}
		return InstantiateWithUuidMap(prefabJson, localToScene);
	}

	bool SavePrefab(GameObject* root, const std::string& name)
	{
		if (!root || !IsValidName(name)) return false;
		std::error_code error;
		std::filesystem::create_directories(prefabDirectory, error);
		if (error) return false;
		std::ofstream file(prefabDirectory / (name + prefabExtension));
		if (!file) return false;
		file << std::setw(4) << BuildPrefabJson(root);
		return file.good();
	}

	GameObject* InstantiatePrefab(const std::string& name)
	{
		if (!IsValidName(name)) return nullptr;
		std::ifstream file(prefabDirectory / (name + prefabExtension));
		if (!file) return nullptr;
		try
		{
			nlohmann::json prefabJson;
			file >> prefabJson;
			return InstantiatePrefabJson(prefabJson);
		}
		catch (const nlohmann::json::exception&)
		{
			return nullptr;
		}
	}

	std::vector<std::string> GetPrefabNames()
	{
		std::vector<std::string> names;
		std::error_code error;
		std::filesystem::directory_iterator files(prefabDirectory, error);
		if (error) return names;
		for (const auto& file : files)
		{
			if (!file.is_regular_file()) continue;
			const std::string filename = file.path().filename().string();
			if (filename.ends_with(prefabExtension))
				names.push_back(filename.substr(0, filename.size() - prefabExtension.size()));
		}
		std::sort(names.begin(), names.end());
		return names;
	}
}
