#include "PrefabUtility.h"

#include "PrefabInstance.h"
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
	const std::filesystem::path PrefabDirectory = std::filesystem::path("Json") / "Prefabs";
	const std::string PrefabExtension = ".prefab.json";

	/**
	 * @brief 子孫を親より後に集め、生成時のルート位置を保つ
	 * @param object 現在のGameObject
	 * @param hierarchy 収集先
	 */
	void CollectHierarchy(GameObject* object, std::vector<GameObject*>& hierarchy)
	{
		hierarchy.push_back(object);
		for (GameObject* child : object->GetChildren())
		{
			CollectHierarchy(child, hierarchy);
		}
	}

	/**
	 * @brief 生成や更新の途中で失敗しないよう、全オブジェクトの基本形式を事前に確かめる
	 * @param prefabJson 検証するプレハブJSON
	 * @return 生成可能な基本形式ならtrue
	 */
	bool IsValidPrefabJson(const nlohmann::json& prefabJson)
	{
		if (!prefabJson.is_object() || !prefabJson.contains("Objects") ||
			!prefabJson["Objects"].is_array() || prefabJson["Objects"].empty())
		{
			return false;
		}
		std::unordered_set<std::string> ids;
		for (const nlohmann::json& object : prefabJson["Objects"])
		{
			if (!object.is_object() || !object.contains("Uuid") || !object["Uuid"].is_string() ||
				!object.contains("Name") || !object["Name"].is_string() ||
				!object.contains("Components") || !object["Components"].is_array() ||
				(object.contains("Active") && !object["Active"].is_boolean()) ||
				(object.contains("Layer") && !object["Layer"].is_number_integer()) ||
				(object.contains("Tag") && !object["Tag"].is_number_integer()) ||
				(object.contains("Space") && !object["Space"].is_number_integer()))
			{
				return false;
			}
			const std::string id = object["Uuid"].get<std::string>();
			if (id.empty() || !ids.insert(id).second)
			{
				return false;
			}
			for (const nlohmann::json& component : object["Components"])
			{
				if (!component.is_object() || !component.contains("Type") || !component["Type"].is_string() ||
					(component.contains("Enable") && !component["Enable"].is_boolean()))
				{
					return false;
				}
			}
		}
		return true;
	}

	/**
	 * @brief 既存のLocalIdを保ち、新しい子だけシーンUUIDをLocalIdにする
	 * @param root 保存元のルート
	 * @param hierarchy 保存する階層
	 * @return シーンUUIDからLocalIdへの対応表
	 */
	std::unordered_map<std::string, std::string> BuildSceneToLocal(
		GameObject* root, const std::vector<GameObject*>& hierarchy)
	{
		std::unordered_map<std::string, std::string> oldIds;
		if (PrefabInstance* instance = root->GetComponent<PrefabInstance>())
		{
			for (const auto& [localId, uuid] : instance->GetObjectMap())
			{
				oldIds.emplace(uuid, localId);
			}
		}
		std::unordered_map<std::string, std::string> sceneToLocal;
		for (GameObject* object : hierarchy)
		{
			const std::string uuid = object->GetUUID();
			const auto found = oldIds.find(uuid);
			sceneToLocal.emplace(uuid, found == oldIds.end() ? uuid : found->second);
		}
		return sceneToLocal;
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
			{
				ClearExternalReferences(it.value(), it.key(), localIds, scene);
			}
		}
		else if (value.is_array())
		{
			for (nlohmann::json& element : value)
			{
				ClearExternalReferences(element, key, localIds, scene);
			}
		}
		else if (value.is_string() && scene)
		{
			const std::string uuid = value.get<std::string>();
			if (localIds.contains(uuid))
			{
				return;
			}
			if (GameObject* target = scene->FindGameObjectByUUID(uuid))
			{
				std::cerr << "PrefabUtility: 外部参照を削除: " << key << " -> " << target->GetName() << '\n';
				value = "";
			}
		}
	}

	/**
	 * @brief プレハブファイルを読み、失敗時は空のJSONを返す
	 * @param name 拡張子を除いたプレハブ名
	 * @return 読み取ったJSON
	 */
	nlohmann::json ReadPrefabFile(const std::string& name)
	{
		if (!PrefabUtility::IsValidPrefabName(name))
		{
			return {};
		}
		std::ifstream file(PrefabDirectory / (name + PrefabExtension));
		if (!file)
		{
			return {};
		}
		try
		{
			nlohmann::json result;
			file >> result;
			return result;
		}
		catch (const nlohmann::json::exception&)
		{
			return {};
		}
	}

	/**
	 * @brief アイテム等のコンポーネントが持つ同名項目を拾わないよう、最上位の表示名を読む
	 * @param id 対象のプレハブの保存用ID
	 * @return 登録された表示名。読み取れない場合は空文字列
	 */
	std::string ReadDisplayName(const std::string& id)
	{
		const nlohmann::json prefabJson = ReadPrefabFile(id);
		const auto found = prefabJson.find("DisplayName");
		if (found == prefabJson.end() || !found->is_string())
		{
			return {};
		}
		return found->get<std::string>();
	}
}

namespace PrefabUtility
{
	/**
	 * @brief パスの逸脱や文字化けを防ぐため、プレハブ名に使える文字を検証する
	 * @param name 拡張子を除いたプレハブ名
	 * @return 半角英数字・_・-のみで構成されていればtrue
	 */
	bool IsValidPrefabName(const std::string& name)
	{
		return !name.empty() && name.find_first_not_of(
			"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-") == std::string::npos;
	}

	void ReplaceStringsInJson(nlohmann::json& json, const std::unordered_map<std::string, std::string>& replaceMap)
	{
		if (json.is_object() || json.is_array())
		{
			for (nlohmann::json& value : json)
			{
				ReplaceStringsInJson(value, replaceMap);
			}
		}
		else if (json.is_string())
		{
			const auto found = replaceMap.find(json.get<std::string>());
			if (found != replaceMap.end())
			{
				json = found->second;
			}
		}
	}

	/**
	 * @brief 保存元のルート情報があればUUID変換後に戻してインスタンスを生成する
	 * @param prefabJson 生成元のプレハブJSON
	 * @param localToScene LocalIdからシーンUUIDへの対応表
	 * @param prefabName 元になったプレハブ名
	 * @param preservedRootState 更新前に保存したルート情報。新規生成ならnullptr
	 * @return 生成したルート。基本形式が不正ならnullptr
	 */
	static GameObject* InstantiateWithUUIDMap(const nlohmann::json& prefabJson,
		const std::unordered_map<std::string, std::string>& localToScene,
		const std::string& prefabName, const nlohmann::json* preservedRootState)
	{
		Scene* scene = SceneManager::GetInstance().GetCurrentScene();
		if (!scene || !IsValidPrefabJson(prefabJson))
		{
			return nullptr;
		}

		// 不正なデータで途中までシーンへ追加しないよう、生成前に全件を確認する。
		for (const nlohmann::json& object : prefabJson["Objects"])
		{
			const std::string localId = object["Uuid"].get<std::string>();
			const auto found = localToScene.find(localId);
			if (found == localToScene.end() || found->second.empty())
			{
				return nullptr;
			}
		}

		// UUIDを参照元・参照先の両方で付け替え、同じインスタンス内の関係を保つ。
		nlohmann::json sceneJson = prefabJson;
		ReplaceStringsInJson(sceneJson, localToScene);

		//既存インスタンスの更新
		if (preservedRootState)
		{
			nlohmann::json& rootJson = sceneJson["Objects"][0];
			rootJson["Name"] = (*preservedRootState)["Name"];
			rootJson["Active"] = (*preservedRootState)["Active"];
			for (const nlohmann::json& savedComponent : (*preservedRootState)["Components"])
			{
				const std::string type = savedComponent.value("Type", "");
				if (type == "Transform" || type == "RectTransform")
				{
					for (nlohmann::json& component : rootJson["Components"])
					{
						if (component.value("Type", "") == type)
						{
							const bool hasPrefabScale = type == "Transform" && component.contains("Scale");
							const nlohmann::json prefabScale = hasPrefabScale ? component["Scale"] : nlohmann::json();
							component = savedComponent;
							if (hasPrefabScale)
							{
								// 配置ごとの位置・回転・親を保ちながら、ルートの大きさをプレハブにそろえる。
								component["Scale"] = prefabScale;
							}
							break;
						}
					}
				}
			}
		}

		//新しいインスタンスの生成時は、プレハブ名をルート名にする
		else if (!prefabName.empty())
		{
			// 新規生成時はルート名をプレハブ名にそろえ、更新時は既存名を上の分岐で保持する。
			sceneJson["Objects"][0]["Name"] = prefabName;
		}
		GameObject* root = nullptr;
		for (const nlohmann::json& object : sceneJson["Objects"])
		{
			GameObject* created = scene->LoadGameObjectFromJson(object);
			if (!root)
			{
				root = created;
			}
		}
		PrefabInstance* instance = root->GetComponent<PrefabInstance>();
		if (!instance)
		{
			instance = root->AddComponent<PrefabInstance>();
		}
		instance->SetPrefabData(prefabName, localToScene);
		return root;
	}

	GameObject* InstantiateWithUUIDMap(const nlohmann::json& prefabJson,
		const std::unordered_map<std::string, std::string>& localToScene, const std::string& prefabName)
	{
		return InstantiateWithUUIDMap(prefabJson, localToScene, prefabName, nullptr);
	}

	nlohmann::json BuildPrefabJson(GameObject* root)
	{
		if (!CanSaveAsPrefab(root))
		{
			return {};
		}
		std::vector<GameObject*> hierarchy;
		CollectHierarchy(root, hierarchy);
		std::unordered_set<std::string> localIds;
		nlohmann::json prefabJson = { { "Objects", nlohmann::json::array() } };
		for (GameObject* object : hierarchy)
		{
			localIds.insert(object->GetUUID());
			nlohmann::json objectJson = object->SaveGameObject();
			nlohmann::json& components = objectJson["Components"];
			components.erase(std::remove_if(components.begin(), components.end(),
				[](const nlohmann::json& component)
				{
					return component.value("Type", "") == "PrefabInstance";
				}), components.end());
			prefabJson["Objects"].push_back(std::move(objectJson));
		}

		// ルートの親だけはプレハブの外にあるため、別シーンではトップレベルへ配置する。
		for (nlohmann::json& component : prefabJson["Objects"][0]["Components"])
		{
			if ((component.value("Type", "") == "Transform" || component.value("Type", "") == "RectTransform") &&
				component.contains("ParentUUID"))
			{
				component["ParentUUID"] = "";
			}
		}
		ClearExternalReferences(prefabJson, "", localIds, SceneManager::GetInstance().GetCurrentScene());
		// 外部参照を先に消す。変換後のLocalIdがシーンUUIDと一致しても内部参照を誤って消さないため。
		ReplaceStringsInJson(prefabJson, BuildSceneToLocal(root, hierarchy));
		return prefabJson;
	}

	GameObject* InstantiatePrefabJson(const nlohmann::json& prefabJson, const std::string& prefabName)
	{
		if (!IsValidPrefabJson(prefabJson))
		{
			return nullptr;
		}
		std::unordered_map<std::string, std::string> localToScene;
		for (const nlohmann::json& object : prefabJson["Objects"])
		{
			const std::string localId = object["Uuid"].get<std::string>();
			localToScene.emplace(localId, GameObject::GenerateUUID());
		}
		return InstantiateWithUUIDMap(prefabJson, localToScene, prefabName);
	}

	/**
	 * @brief JSONを作らずに保存階層へ入れ子プレハブが含まれるか調べる
	 * @param root 保存する階層のルート
	 * @return 祖先またはルート以外の子孫にPrefabInstanceが無ければtrue
	 */
	bool CanSaveAsPrefab(GameObject* root)
	{
		if (!root)
		{
			return false;
		}
		for (GameObject* parent = root->GetParent(); parent; parent = parent->GetParent())
		{
			if (parent->GetComponent<PrefabInstance>())
			{
				std::cerr << "PrefabUtility: インスタンス内の子は保存できません: " << root->GetName() << '\n';
				return false;
			}
		}
		std::vector<GameObject*> hierarchy;
		CollectHierarchy(root, hierarchy);
		// ルート自身は既存プレハブの上書き保存に使えるため、子孫だけを検査する。
		for (size_t index = 1; index < hierarchy.size(); ++index)
		{
			if (hierarchy[index]->GetComponent<PrefabInstance>())
			{
				std::cerr << "PrefabUtility: 入れ子プレハブは保存できません: " << hierarchy[index]->GetName() << '\n';
				return false;
			}
		}
		return true;
	}

	void LinkToPrefab(GameObject* root, const std::string& name)
	{
		if (!root || name.empty())
		{
			return;
		}
		std::vector<GameObject*> hierarchy;
		CollectHierarchy(root, hierarchy);
		std::unordered_map<std::string, std::string> localToScene;
		for (const auto& [uuid, localId] : BuildSceneToLocal(root, hierarchy))
		{
			localToScene.emplace(localId, uuid);
		}
		PrefabInstance* instance = root->GetComponent<PrefabInstance>();
		if (!instance)
		{
			instance = root->AddComponent<PrefabInstance>();
		}
		instance->SetPrefabData(name, localToScene);
	}

	bool SavePrefab(GameObject* root, const std::string& name, const std::optional<std::string>& displayName)
	{
		if (!root || !IsValidPrefabName(name))
		{
			return false;
		}
		nlohmann::json prefabJson = BuildPrefabJson(root);
		if (prefabJson.is_null())
		{
			return false;
		}
		std::error_code error;
		std::filesystem::create_directories(PrefabDirectory, error);
		if (error)
		{
			return false;
		}
		// オブジェクトから再構築したJSONには表示名が含まれないので、上書き前に保存先から引き継ぐ。
		const std::string label = displayName ? *displayName : ReadDisplayName(name);
		if (!label.empty())
		{
			prefabJson["DisplayName"] = label;
		}
		std::ofstream file(PrefabDirectory / (name + PrefabExtension));
		if (!file)
		{
			return false;
		}
		file << std::setw(4) << prefabJson;
		file.close();
		if (!file)
		{
			return false;
		}
		LinkToPrefab(root, name);
		return true;
	}

	/**
	 * @brief 有効な名前のプレハブファイルが保存先に存在するか調べる
	 * @param name 拡張子を除いたプレハブ名
	 * @return 通常ファイルとして存在すればtrue
	 */
	bool PrefabFileExists(const std::string& name)
	{
		if (!IsValidPrefabName(name))
		{
			return false;
		}
		std::error_code error;
		return std::filesystem::is_regular_file(PrefabDirectory / (name + PrefabExtension), error) && !error;
	}

	/**
	 * @brief ルートからPrefabInstanceだけを外し、GameObjectを残す
	 * @param root 紐付けを解除するルート
	 */
	void UnlinkFromPrefab(GameObject* root)
	{
		if (root)
		{
			if (PrefabInstance* instance = root->GetComponent<PrefabInstance>())
			{
				root->RemoveComponent(instance);
			}
		}
	}

	/**
	 * @brief プレハブファイルを削除し、現在のシーンにある同名インスタンスの紐付けを外す
	 * @param name 拡張子を除いたプレハブ名
	 * @return Edit中にファイル削除と紐付け解除ができた場合true
	 */
	bool DeletePrefab(const std::string& name)
	{
		if (!SceneManager::GetInstance().IsEditMode() || !IsValidPrefabName(name))
		{
			return false;
		}
		std::error_code error;
		if (!std::filesystem::remove(PrefabDirectory / (name + PrefabExtension), error) || error)
		{
			return false;
		}
		for (GameObject* instance : FindInstances(name))
		{
			UnlinkFromPrefab(instance);
		}
		return true;
	}

	GameObject* InstantiatePrefab(const std::string& name)
	{
		return InstantiatePrefabJson(ReadPrefabFile(name), name);
	}

	GameObject* UpdateInstanceFromJson(GameObject* instanceRoot, const nlohmann::json& prefabJson)
	{
		SceneManager& manager = SceneManager::GetInstance();
		if (!manager.IsEditMode() || !instanceRoot || instanceRoot->IsDestroyed() || !IsValidPrefabJson(prefabJson))
		{
			return nullptr;
		}
		PrefabInstance* instance = instanceRoot->GetComponent<PrefabInstance>();
		if (!instance || instance->GetPrefabName().empty())
		{
			return nullptr;
		}

		std::vector<GameObject*> hierarchy;
		CollectHierarchy(instanceRoot, hierarchy);
		// 入れ子のインスタンスは再生成の対象に含まれないため、破棄前に更新全体を止める。
		for (size_t index = 1; index < hierarchy.size(); ++index)
		{
			if (hierarchy[index]->GetComponent<PrefabInstance>())
			{
				std::cerr << "入れ子のインスタンスがあるため更新できません: " << hierarchy[index]->GetName() << '\n';
				return nullptr;
			}
		}
		const nlohmann::json rootState = instanceRoot->SaveGameObject();
		const std::string rootType = instanceRoot->GetSpace() == GameObjectSpace::UI ? "RectTransform" : "Transform";
		nlohmann::json rootTransform;
		for (const nlohmann::json& component : rootState["Components"])
		{
			if (component.value("Type", "") == rootType)
			{
				rootTransform = component;
				break;
			}
		}
		bool hasRootTransform = false;
		for (const nlohmann::json& component : prefabJson["Objects"][0]["Components"])
		{
			if (component.value("Type", "") == rootType)
			{
				hasRootTransform = true;
				break;
			}
		}
		if (rootTransform.is_null() || !hasRootTransform)
		{
			return nullptr;
		}
		const std::string prefabName = instance->GetPrefabName();
		const std::unordered_map<std::string, std::string> oldMap = instance->GetObjectMap();
		std::unordered_set<std::string> hierarchyIds;
		std::unordered_set<std::string> knownIds;
		for (GameObject* object : hierarchy)
		{
			hierarchyIds.insert(object->GetUUID());
		}
		for (const auto& [localId, uuid] : oldMap)
		{
			knownIds.insert(uuid);
		}

		Scene* scene = manager.GetCurrentScene();
		if (!scene)
		{
			return nullptr;
		}
		std::unordered_map<std::string, std::string> localToScene;
		for (const nlohmann::json& object : prefabJson["Objects"])
		{
			const std::string localId = object["Uuid"].get<std::string>();
			const auto found = oldMap.find(localId);
			// 階層内で使われているかシーンに存在しないUUIDだけを再利用し、外へ移動した子との重複を避ける。
			if (found != oldMap.end() &&
				(hierarchyIds.contains(found->second) || !scene->FindGameObjectByUUID(found->second)))
			{
				localToScene.emplace(localId, found->second);
			}
			else
			{
				localToScene.emplace(localId, GameObject::GenerateUUID());
			}
		}

		// 子から消すと、親のDestroyが残った子を走査して親を付け替える処理を避けられる。
		for (auto it = hierarchy.rbegin(); it != hierarchy.rend(); ++it)
		{
			if (*it != instanceRoot && !knownIds.contains((*it)->GetUUID()))
			{
				std::cerr << "PrefabUtility: 追加された子を削除: " << (*it)->GetName() << '\n';
			}
			(*it)->Destroy();
		}

		// 同一フレームでは旧・新オブジェクトのUUIDが重なるが、検索は破棄予定を飛ばし、
		// 新しい親子関係は次のStartEditorで全オブジェクトを追加してから解決される。
		return InstantiateWithUUIDMap(prefabJson, localToScene, prefabName, &rootState);
	}

	std::vector<GameObject*> FindInstances(const std::string& prefabName)
	{
		std::vector<GameObject*> instances;
		Scene* scene = SceneManager::GetInstance().GetCurrentScene();
		if (!scene || prefabName.empty())
		{
			return instances;
		}
		for (GameObject* object : scene->GetRawCurrentSceneGameObjects())
		{
			if (!object->IsDestroyed())
			{
				PrefabInstance* instance = object->GetComponent<PrefabInstance>();
				if (instance && instance->GetPrefabName() == prefabName)
				{
					instances.push_back(object);
				}
			}
		}
		return instances;
	}

	GameObject* FindInstanceRoot(GameObject* object)
	{
		for (GameObject* current = object; current; current = current->GetParent())
		{
			if (current->GetComponent<PrefabInstance>())
			{
				return current;
			}
		}
		return nullptr;
	}

	std::vector<GameObject*> UpdateAllInstancesFromJson(const std::string& prefabName, const nlohmann::json& prefabJson)
	{
		std::vector<GameObject*> updated;
		if (!SceneManager::GetInstance().IsEditMode() || !IsValidPrefabJson(prefabJson))
		{
			return updated;
		}
		for (GameObject* root : FindInstances(prefabName))
		{
			if (GameObject* replacement = UpdateInstanceFromJson(root, prefabJson))
			{
				updated.push_back(replacement);
			}
		}
		return updated;
	}

	GameObject* UpdateInstance(GameObject* instanceRoot)
	{
		if (!SceneManager::GetInstance().IsEditMode() || !instanceRoot)
		{
			return nullptr;
		}
		PrefabInstance* instance = instanceRoot->GetComponent<PrefabInstance>();
		return instance ? UpdateInstanceFromJson(instanceRoot, ReadPrefabFile(instance->GetPrefabName())) : nullptr;
	}

	std::vector<GameObject*> UpdateAllInstances(const std::string& prefabName)
	{
		return UpdateAllInstancesFromJson(prefabName, ReadPrefabFile(prefabName));
	}

	std::vector<std::string> GetPrefabNames()
	{
		std::vector<std::string> names;
		std::error_code error;
		std::filesystem::directory_iterator files(PrefabDirectory, error);
		if (error)
		{
			return names;
		}
		for (const std::filesystem::directory_entry& file : files)
		{
			if (!file.is_regular_file())
			{
				continue;
			}
			const std::string filename = file.path().filename().string();
			if (filename.ends_with(PrefabExtension))
			{
				names.push_back(filename.substr(0, filename.size() - PrefabExtension.size()));
			}
		}
		std::sort(names.begin(), names.end());
		return names;
	}

	std::vector<PrefabListEntry> GetPrefabEntries()
	{
		std::vector<PrefabListEntry> entries;
		for (const std::string& id : GetPrefabNames())
		{
			entries.push_back({ id, ReadDisplayName(id) });
		}
		return entries;
	}
}
