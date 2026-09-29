#include "PrefabManager.h"
#include "PrefabSerializer.h"
#include "PrefabPath.h"
#include "Scene.h"
#include "SceneManager.h"
#include "GameObject.h"
#include "ComponentFactory.h"
#include "Transform.h"
#include <filesystem>
#include <random>
#include <sstream>
#include <set>
#include <imgui.h>

namespace
{
	using Json = nlohmann::json;
	/** @brief Asset・Instance用の識別子をScene UUIDと独立に発行する @return 新しい識別子 */
	std::string NewId()
	{
		std::random_device random;
		std::ostringstream stream;
		stream << std::hex;
		for (int index = 0; index < 4; ++index) stream << random() << (index == 3 ? "" : "-");
		return stream.str();
	}
	/** @brief 同じファイルへの表記差を操作・Instance検索で統一する @param path 入力パス @return 正規化パス */
	std::string NormalPath(const std::string& path)
	{
		const auto value = PrefabFilePath(path).lexically_normal().generic_u8string();
		return std::string(value.begin(), value.end());
	}
	/** @brief プロセスに依存しないSignatureを正規化JSONから作る @param data 正規化データ @return 安定Signature */
	std::string Signature(const Json& data)
	{
		std::uint64_t hash = 14695981039346656037ull;
		for (const unsigned char byte : data.dump()) { hash ^= byte; hash *= 1099511628211ull; }
		std::ostringstream stream;
		stream << "v1:" << std::hex << hash;
		return stream.str();
	}
	/** @brief 実体を変更せずTypeとProperty契約を調べるための一時所有領域 */
	struct AssetSchema
	{
		std::vector<std::unique_ptr<GameObject>> objects;
		std::map<std::string, std::map<std::string, Component*>> components;
		std::string structure;
		std::string nonReloadable;
	};
	/** @brief 参照形式をScene UUIDへ解決しNoneとAsset継承を区別する @param value 保存参照 @param record Instance情報 @return Scene UUID */
	std::string ReferenceUuid(const Json& value, const PrefabInstanceRecord& record)
	{
		if (value.is_string()) return value.get<std::string>();
		const auto kind = value.at("ReferenceType").get<std::string>();
		if (kind == "None") return {};
		if (kind == "PrefabObject") return record.objectUuidMap.at(value.at("PrefabObjectId").get<std::string>());
		if (kind == "SceneObject") return value.at("Uuid").get<std::string>();
		throw std::invalid_argument("ReferenceTypeが不正です");
	}
	/** @brief Prefab内外の参照を明示した保存表現へ変換する @param uuid Scene UUID @param record Instance情報 @return 参照データ */
	Json SaveReference(const std::string& uuid, const PrefabInstanceRecord& record)
	{
		if (uuid.empty()) return Json{ {"ReferenceType", "None"} };
		for (const auto& [id, mapped] : record.objectUuidMap)
			if (uuid == mapped) return Json{ {"ReferenceType", "PrefabObject"}, {"PrefabObjectId", id} };
		return Json{ {"ReferenceType", "SceneObject"}, {"Uuid", uuid} };
	}
	/** @brief IDと型の対応を維持したままAssetのPropertyと互換性を検証する @param asset Asset @param path 表示パス @param schema 契約の一時所有領域 @return 検証結果 */
	PrefabResult InspectAsset(const Json& asset, const std::string& path, AssetSchema& schema)
	{
		const auto format = PrefabSerializer::Validate(asset, path);
		if (!format) return format;
		Json structure = { {"Root", asset["RootObjectId"]}, {"Objects", Json::object()} };
		Json basic = Json::object();
		try
		{
			std::set<std::string> objectIds;
			for (const auto& object : asset["Objects"]) objectIds.insert(object["ObjectId"].get<std::string>());
			for (const auto& object : asset["Objects"])
			{
				const auto id = object["ObjectId"].get<std::string>();
				auto owned = std::make_unique<GameObject>();
				owned->SetDeferredLifecycle(true);
				owned->PrepareDeserialize(object);
				Json objectStructure = { {"Parent", object["ParentObjectId"]}, {"Space", object["Space"]}, {"Components", Json::object()} };
				Json objectBasic = object;
				objectBasic.erase("ObjectId"); objectBasic.erase("ParentObjectId"); objectBasic.erase("Components");
				for (const auto& componentData : object["Components"])
				{
					const auto componentId = componentData["PrefabComponentId"].get<std::string>();
					Component* component = nullptr;
					for (const auto& candidate : owned->components)
						if (candidate->GetPrefabComponentId() == componentId) component = candidate.get();
					if (!component) throw std::invalid_argument("ComponentIdと実体の対応が不正です");
					schema.components[id][componentId] = component;
					objectStructure["Components"][componentId] = component->GetTypeName();
					Json componentBasic = componentData;
					componentBasic.erase("Type"); componentBasic.erase("PrefabComponentId");
					Json values = Json::object();
					const auto allowed = component->SaveComponent();
					for (const auto& [key, value] : componentData.items())
						if (key != "Type" && key != "Enable" && key != "PrefabComponentId" && !allowed.contains(key))
						{
							auto result = PrefabResult::Failure("Invalid Property", path, "未登録の保存項目です");
							result.objectId = id; result.componentId = componentId; result.propertyKey = key;
							return result;
						}
					for (const auto& property : component->GetProperties().GetProperties())
					{
						if (property.referenceUsage == ReferenceUsage::RuntimeOnly)
						{
							if (componentData.contains(property.key)) throw std::invalid_argument("RuntimeOnly参照をAssetへ保存できません");
                            continue;
                        }
                        if (!HasFlag(property.flags, PropertyFlags::Serialize) || property.key.empty()) continue;
                        if (std::string(component->GetTypeName()) == "Transform" && property.key == "ParentUUID" && componentData.contains(property.key))
                            throw std::invalid_argument("Assetの親はParentObjectIdで保存してください");
                        if (property.policy == PrefabOverridePolicy::NotOverrideable && !componentData.contains(property.key)) continue;
						if (!componentData.contains(property.key)) throw std::invalid_argument("保存対象Propertyが不足しています: " + property.key);
						Json value = componentData[property.key];
						if (property.type == PropertyType::GameObjectReference)
						{
							if (!value.is_object()) throw std::invalid_argument("Asset参照はNoneまたはPrefabObject形式が必要です");
							const auto kind = value.at("ReferenceType").get<std::string>();
							if (kind == "PrefabObject")
							{
								if (!objectIds.contains(value.at("PrefabObjectId").get<std::string>())) throw std::invalid_argument("内部参照先が存在しません");
							}
							else if (kind != "None") throw std::invalid_argument("外部Scene参照をAssetへ保存できません");
							value = "";
						}
						std::string error;
						if (!component->GetProperties().ValidateValue(property.key, value, error))
						{
							auto result = PrefabResult::Failure("Invalid Property", path, error);
							result.objectId = id; result.componentId = componentId; result.propertyKey = property.key;
							return result;
						}
						values[property.key] = value;
						if (property.policy == PrefabOverridePolicy::Overrideable) componentBasic.erase(property.key);
					}
					std::string error;
					if (!component->ValidateProperties(values, error)) return PrefabResult::Failure("Invalid Property", path, error);
					objectBasic["Components"][componentId] = componentBasic;
				}
				structure["Objects"][id] = objectStructure;
				basic[id] = objectBasic;
				schema.objects.push_back(std::move(owned));
			}
			schema.structure = Signature(structure);
			schema.nonReloadable = Signature(basic);
			return {};
		}
		catch (const std::exception& e) { return PrefabResult::Failure("Invalid Prefab", path, e.what()); }
	}
	/** @brief AssetとOverrideを実体未変更の完全データへ合成する @param asset Asset @param schema Property契約 @param record 保存情報 @param expanded 展開先 @return 検証結果 */
	PrefabResult Expand(const Json& asset, AssetSchema& schema, PrefabInstanceRecord& record, std::vector<Json>& expanded)
	{
		try
		{
			record.rootObjectId = asset["RootObjectId"].get<std::string>();
			for (const auto& object : asset["Objects"])
			{
				const auto id = object["ObjectId"].get<std::string>();
				if (!record.objectUuidMap.contains(id)) record.objectUuidMap[id] = NewId();
			}
			std::map<std::string, Json> objects;
			for (const auto& saved : asset["Objects"])
			{
				Json object = saved;
				const auto id = saved["ObjectId"].get<std::string>();
				object.erase("ObjectId"); object.erase("ParentObjectId");
				object["Uuid"] = record.objectUuidMap.at(id);
				object["PrefabInstanceId"] = record.instanceId;
				object["PrefabObjectId"] = id;
				for (auto& component : object["Components"])
				{
					const auto componentId = component["PrefabComponentId"].get<std::string>();
					for (const auto& property : schema.components.at(id).at(componentId)->GetProperties().GetProperties())
						if (property.type == PropertyType::GameObjectReference && property.referenceUsage == ReferenceUsage::Serialized && component.contains(property.key))
							component[property.key] = ReferenceUuid(component[property.key], record);
					if (component["Type"] == "Transform")
					{
						const auto parent = saved["ParentObjectId"].get<std::string>();
						component["ParentUUID"] = parent.empty() ? "" : record.objectUuidMap.at(parent);
						if (id == record.rootObjectId)
						{
							if (record.rootPlacement.empty()) record.rootPlacement = { {"Position", Json{{"x", 0.0f}, {"y", 0.0f}, {"z", 0.0f}}}, {"Rotation", component["Rotation"]} };
							component["Position"] = record.rootPlacement.at("Position");
							component["Rotation"] = record.rootPlacement.at("Rotation");
						}
					}
				}
				objects[id] = std::move(object);
			}
			Json valid = Json::array();
			for (const auto& item : record.overrides)
			{
				const auto objectId = item.at("ObjectId").get<std::string>();
				const auto componentId = item.at("ComponentId").get<std::string>();
				const auto key = item.at("Property").get<std::string>();
				const auto foundObject = schema.components.find(objectId);
				Component* component = nullptr;
				if (foundObject != schema.components.end())
				{
					const auto foundComponent = foundObject->second.find(componentId);
					if (foundComponent != foundObject->second.end()) component = foundComponent->second;
				}
				const auto* property = component ? component->GetProperties().Find(key) : nullptr;
				if (!property || property->policy != PrefabOverridePolicy::Overrideable || !HasFlag(property->flags, PropertyFlags::Serialize) ||
					(objectId == record.rootObjectId && std::string(component->GetTypeName()) == "Transform" && (key == "Position" || key == "Rotation")))
				{
					// 不明な対象を推測で別Componentへ適用せず、保存情報をInvalidとして維持する。
					record.invalidOverrides.push_back(item);
					continue;
				}
				Json value = item.at("Value");
				if (property->type == PropertyType::GameObjectReference) value = ReferenceUuid(value, record);
				for (auto& data : objects.at(objectId)["Components"])
					if (data["PrefabComponentId"] == componentId) data[key] = value;
				valid.push_back(item);
			}
			record.overrides = std::move(valid);
			for (auto& [id, object] : objects)
			{
				for (const auto& data : object["Components"])
				{
					Component* component = schema.components.at(id).at(data["PrefabComponentId"].get<std::string>());
					Json values = Json::object();
					for (const auto& property : component->GetProperties().GetProperties())
					{
						if (property.key.empty() || !HasFlag(property.flags, PropertyFlags::Serialize) || property.referenceUsage == ReferenceUsage::RuntimeOnly || !data.contains(property.key)) continue;
						std::string error;
						if (!component->GetProperties().ValidateValue(property.key, data[property.key], error))
						{
							auto result = PrefabResult::Failure("Invalid Property", record.prefabPath, error);
							result.objectId = id; result.componentId = component->GetPrefabComponentId(); result.propertyKey = property.key;
							return result;
						}
						values[property.key] = data[property.key];
					}
					std::string error;
					if (!component->ValidateProperties(values, error)) return PrefabResult::Failure("Invalid Property", record.prefabPath, error);
				}
			}
			for (auto& [id, object] : objects) expanded.push_back(std::move(object));
			record.structureSignature = schema.structure;
			record.nonReloadableDataSignature = schema.nonReloadable;
			record.status = "Ready";
			return {};
		}
		catch (const std::exception& e) { return PrefabResult::Failure("Invalid Property", record.prefabPath, e.what()); }
	}
}

PrefabResult PrefabManager::Create(Scene& scene, GameObject& root, const std::string& inputPath)
{
	const auto path = NormalPath(inputPath);
	if (!SceneManager::GetInstance().IsEditMode()) return PrefabResult::Failure("Edit Only", path, "Prefab作成はEdit限定です");
	if (root.GetScene() != &scene || root.GetParent() || root.GetSpace() != GameObjectSpace::World || root.IsPrefabInstance())
		return PrefabResult::Failure("Invalid Selection", path, "Scene直下の通常World Objectを選択してください");
    std::error_code pathError;
    if (std::filesystem::exists(PrefabFilePath(path), pathError)) return PrefabResult::Failure("Asset Exists", path, "新しいPrefab名を指定してください");
    if (pathError) return PrefabResult::Failure("Save Failed", path, "保存先を確認できません: " + pathError.message());
	std::vector<GameObject*> targets{ &root };
	for (std::size_t index = 0; index < targets.size(); ++index)
	{
		if (targets[index]->GetScene() != &scene || targets[index]->GetIsDestroy() ||
            targets[index]->GetSpace() != GameObjectSpace::World || targets[index]->IsPrefabInstance())
			return PrefabResult::Failure("Unsupported Prefab", path, "UIまたはNested Prefabを含む階層は作成できません");
		for (auto* child : targets[index]->GetChildren()) targets.push_back(child);
	}
	PrefabInstanceRecord record;
	record.prefabPath = path;
	record.instanceId = NewId();
	std::map<GameObject*, std::string> objectIds;
	std::map<Component*, std::string> componentIds;
	for (auto* target : targets)
	{
		objectIds[target] = NewId();
		record.objectUuidMap[objectIds.at(target)] = target->GetUUID();
		for (const auto& component : target->components) componentIds[component.get()] = NewId();
	}
	record.rootObjectId = objectIds.at(&root);
	record.rootPlacement = { {"Position", root.GetTransform()->GetProperties().ReadValue("Position")}, {"Rotation", root.GetTransform()->GetProperties().ReadValue("Rotation")} };
	Json asset = { {"PrefabVersion", 1}, {"RootObjectId", record.rootObjectId}, {"Objects", Json::array()} };
	for (auto* target : targets)
	{
		Json object = target->SaveGameObject();
		object.erase("Uuid");
		object["ObjectId"] = objectIds.at(target);
		object["ParentObjectId"] = target->GetParent() ? objectIds.at(target->GetParent()) : "";
		object["Components"] = Json::array();
		for (const auto& component : target->components)
		{
			Json data = component->SaveComponent();
			data["Type"] = component->GetTypeName();
			data["Enable"] = component->GetEnable();
			data["PrefabComponentId"] = componentIds.at(component.get());
			if (std::string(component->GetTypeName()) == "Transform") data.erase("ParentUUID");
			for (const auto& property : component->GetProperties().GetProperties())
			{
				if (property.referenceUsage == ReferenceUsage::RuntimeOnly) { data.erase(property.key); continue; }
				if (property.type != PropertyType::GameObjectReference || !HasFlag(property.flags, PropertyFlags::Serialize)) continue;
				const auto reference = SaveReference(component->GetProperties().ReadValue(property.key).get<std::string>(), record);
				if (reference["ReferenceType"] == "SceneObject")
				{
					data[property.key] = { {"ReferenceType", "None"} };
					record.overrides.push_back({ {"ObjectId", objectIds.at(target)}, {"ComponentId", componentIds.at(component.get())}, {"Property", property.key}, {"Value", reference} });
				}
				else data[property.key] = reference;
			}
			object["Components"].push_back(std::move(data));
		}
		asset["Objects"].push_back(std::move(object));
	}
	AssetSchema schema;
	auto result = InspectAsset(asset, path, schema);
	if (!result) return result;
	result = PrefabSerializer::SaveAtomic(path, asset);
	if (!result) return result;
	// 保存成功まで既存実体にIDを付与せず、作成失敗で半端なPrefab接続を残さない。
	record.structureSignature = schema.structure;
	record.nonReloadableDataSignature = schema.nonReloadable;
	for (auto* target : targets)
	{
		target->SetPrefabMembership(record.instanceId, objectIds.at(target));
		for (const auto& component : target->components) component->SetPrefabComponentId(componentIds.at(component.get()));
	}
	scene.prefabInstances.emplace(record.instanceId, std::move(record));
	return {};
}

PrefabResult PrefabManager::ExpandRecord(PrefabInstanceRecord& record, std::vector<Json>& objects)
{
	Json asset;
	auto result = PrefabSerializer::Load(record.prefabPath, asset);
	if (!result) { record.status = result.errorType == "Missing Prefab" ? "Missing Prefab" : "Invalid Prefab"; return result; }
	AssetSchema schema;
	result = InspectAsset(asset, record.prefabPath, schema);
	if (!result) { record.status = "Invalid Prefab"; return result; }
	auto candidate = record;
	std::vector<Json> expanded;
	result = Expand(asset, schema, candidate, expanded);
	if (!result) { record.status = "Invalid Prefab"; return result; }
	record = std::move(candidate);
	for (auto& object : expanded) objects.push_back(std::move(object));
	return {};
}

PrefabResult PrefabManager::LoadInstance(Scene& scene, PrefabInstanceRecord& record)
{
	std::vector<Json> data;
	auto candidate = record;
	auto result = ExpandRecord(candidate, data);
	if (!result) { record.status = candidate.status; return result; }
	std::vector<std::unique_ptr<GameObject>> objects;
	try
	{
		for (const auto& item : data)
		{
			auto object = std::make_unique<GameObject>();
			object->SetDeferredLifecycle(true);
			object->PrepareDeserialize(item);
			objects.push_back(std::move(object));
		}
		for (std::size_t index = 0; index < objects.size(); ++index) objects[index]->FinishDeserialize(data[index]);
	}
	catch (const std::exception& e) { return PrefabResult::Failure("Build Failed", record.prefabPath, e.what()); }
	record = std::move(candidate);
	scene.prefabInstances.insert_or_assign(record.instanceId, record);
	scene.BeginBuild();
	for (auto& object : objects) scene.Instantiate(std::move(object));
	scene.EndBuild(PropertyUpdateSource::PrefabLoad);
	return {};
}

PrefabResult PrefabManager::Instantiate(Scene& scene, const std::string& path, GameObject** root)
{
	PrefabInstanceRecord record;
	record.prefabPath = NormalPath(path);
	record.instanceId = NewId();
	record.runtimeCreated = SceneManager::GetInstance().IsRuntimeSession();
	const auto result = LoadInstance(scene, record);
	if (!result) return result;
	if (root) *root = scene.FindGameObjectByUUID(record.objectUuidMap.at(record.rootObjectId));
	return {};
}

namespace
{
	/** @brief 検証済みPropertyを既存Componentへ一括適用するための計画 */
	struct ComponentUpdate { Component* component = nullptr; Json values; std::vector<std::string> keys; };
	/** @brief 全対象の互換性・最終値を確定前に検証する @param scene 対象Scene @param asset Asset @param schema Property契約 @param record 更新予定Record @param updates 更新計画 @return 検証結果 */
	PrefabResult PlanUpdate(Scene& scene, const Json& asset, AssetSchema& schema, PrefabInstanceRecord& record, std::vector<ComponentUpdate>& updates)
	{
		if (record.status != "Ready") return PrefabResult::Failure("Instance Unavailable", record.prefabPath, "実体のないInstanceはScene再ロードで復旧してください");
		if (record.structureSignature != schema.structure) return PrefabResult::Failure("Structural Mismatch", record.prefabPath, "Prefab構造が変わっています");
		if (record.nonReloadableDataSignature != schema.nonReloadable) return PrefabResult::Failure("Unsupported Prefab Change", record.prefabPath, "V1 Reload対象外の基本データが変わっています");
		std::vector<Json> expanded;
		const auto result = Expand(asset, schema, record, expanded);
		if (!result) return result;
		std::size_t memberCount = 0;
		for (auto* object : scene.GetAllGameObjects())
			if (!object->GetIsDestroy() && object->GetPrefabInstanceId() == record.instanceId) ++memberCount;
		if (memberCount != expanded.size()) return PrefabResult::Failure("Structural Mismatch", record.prefabPath, "InstanceのObject数が一致しません");
		for (const auto& data : expanded)
		{
			GameObject* object = scene.FindGameObjectByUUID(data["Uuid"].get<std::string>());
			if (!object || object->GetPrefabInstanceId() != record.instanceId || object->GetPrefabObjectId() != data["PrefabObjectId"].get<std::string>() || object->components.size() != data["Components"].size())
				return PrefabResult::Failure("Structural Mismatch", record.prefabPath, "Instanceの構成が一致しません");
			for (const auto& saved : data["Components"])
			{
				Component* target = nullptr;
				for (const auto& component : object->components)
					if (component->GetPrefabComponentId() == saved["PrefabComponentId"].get<std::string>()) target = component.get();
				if (!target || std::string(target->GetTypeName()) != saved["Type"].get<std::string>())
					return PrefabResult::Failure("Structural Mismatch", record.prefabPath, "InstanceのComponent IDまたはTypeが一致しません");
				if (std::string(target->GetTypeName()) == "Transform")
				{
					const std::string parentUuid = object->GetParent() ? object->GetParent()->GetUUID() : "";
					if (parentUuid != saved["ParentUUID"].get<std::string>()) return PrefabResult::Failure("Structural Mismatch", record.prefabPath, "InstanceのHierarchyが一致しません");
				}
				ComponentUpdate update;
				update.component = target;
				update.values = Json::object();
				Json finalValues = Json::object();
				for (const auto& property : target->GetProperties().GetProperties())
				{
					if (property.key.empty() || !HasFlag(property.flags, PropertyFlags::Serialize) || property.referenceUsage == ReferenceUsage::RuntimeOnly) continue;
					finalValues[property.key] = target->GetProperties().ReadValue(property.key);
					if (property.policy != PrefabOverridePolicy::Overrideable) continue;
					if (object->GetPrefabObjectId() == record.rootObjectId && std::string(target->GetTypeName()) == "Transform" && (property.key == "Position" || property.key == "Rotation")) continue;
					std::string error;
					if (!saved.contains(property.key) || !target->GetProperties().ValidateValue(property.key, saved[property.key], error))
						return PrefabResult::Failure("Invalid Property", record.prefabPath, error);
					update.values[property.key] = saved[property.key];
					finalValues[property.key] = saved[property.key];
					update.keys.push_back(property.key);
				}
				std::string error;
				if (!target->ValidateProperties(finalValues, error)) return PrefabResult::Failure("Invalid Property", record.prefabPath, error);
				if (!update.keys.empty()) updates.push_back(std::move(update));
			}
		}
		return {};
	}
	/** @brief 全検証成功後に値を確定し各Componentへ一度だけ派生更新を通知する @param updates 検証済み計画 @param source 更新元 */
	void CommitUpdates(const std::vector<ComponentUpdate>& updates, PropertyUpdateSource source)
	{
		for (const auto& update : updates)
			for (const auto& [key, value] : update.values.items()) update.component->GetProperties().WriteValue(key, value);
		// 他Componentの値も最終状態になってからHookを呼び、途中状態の観測と適用順依存を防ぐ。
		for (const auto& update : updates) update.component->OnPropertiesApplied(update.keys, source);
	}
}

PrefabResult PrefabManager::Reload(Scene& scene, const std::string& inputPath)
{
	const auto path = NormalPath(inputPath);
	if (!SceneManager::GetInstance().IsEditMode()) return PrefabResult::Failure("Edit Only", path, "ReloadはEdit限定です");
	Json asset;
	auto result = PrefabSerializer::Load(path, asset);
	if (!result) return result;
	AssetSchema schema;
	result = InspectAsset(asset, path, schema);
	if (!result) return result;
	std::map<std::string, PrefabInstanceRecord> candidates;
	std::vector<ComponentUpdate> updates;
	for (const auto& [id, record] : scene.prefabInstances)
	{
		if (NormalPath(record.prefabPath) != path) continue;
		auto candidate = record;
		result = PlanUpdate(scene, asset, schema, candidate, updates);
		if (!result) return result;
		candidates.emplace(id, std::move(candidate));
	}
	CommitUpdates(updates, PropertyUpdateSource::Reload);
	for (auto& [id, record] : candidates) scene.prefabInstances.at(id) = std::move(record);
	return {};
}

PrefabResult PrefabManager::Revert(Scene& scene, const std::string& instanceId)
{
	if (!SceneManager::GetInstance().IsEditMode()) return PrefabResult::Failure("Edit Only", "", "RevertはEdit限定です");
	const auto found = scene.prefabInstances.find(instanceId);
	if (found == scene.prefabInstances.end()) return PrefabResult::Failure("Instance Missing", "", "Instanceが存在しません");
	auto candidate = found->second;
	Json asset;
	auto result = PrefabSerializer::Load(candidate.prefabPath, asset);
	if (!result) return result;
	AssetSchema schema;
	result = InspectAsset(asset, candidate.prefabPath, schema);
	if (!result) return result;
	candidate.overrides = Json::array();
	std::vector<ComponentUpdate> updates;
	result = PlanUpdate(scene, asset, schema, candidate, updates);
	if (!result) return result;
	CommitUpdates(updates, PropertyUpdateSource::Revert);
	found->second = std::move(candidate);
	return {};
}

PrefabResult PrefabManager::Apply(Scene& scene, const std::string& instanceId)
{
	if (!SceneManager::GetInstance().IsEditMode()) return PrefabResult::Failure("Edit Only", "", "ApplyはEdit限定です");
	const auto found = scene.prefabInstances.find(instanceId);
	if (found == scene.prefabInstances.end()) return PrefabResult::Failure("Instance Missing", "", "Instanceが存在しません");
	auto& record = found->second;
    if (record.status != "Ready") return PrefabResult::Failure("Instance Unavailable", record.prefabPath, "実体のないInstanceへApplyできません");
	Json asset;
	auto result = PrefabSerializer::Load(record.prefabPath, asset);
	if (!result) return result;
	AssetSchema schema;
	result = InspectAsset(asset, record.prefabPath, schema);
	if (!result) return result;
	if (record.structureSignature != schema.structure || record.nonReloadableDataSignature != schema.nonReloadable)
		return PrefabResult::Failure("Incompatible Prefab", record.prefabPath, "互換性のないAssetへApplyできません");
	Json remaining = Json::array();
	try
	{
		for (const auto& item : record.overrides)
		{
			const auto id = item.at("ObjectId").get<std::string>();
			const auto componentId = item.at("ComponentId").get<std::string>();
			const auto key = item.at("Property").get<std::string>();
			const auto* property = schema.components.at(id).at(componentId)->GetProperties().Find(key);
			if (!property || property->policy != PrefabOverridePolicy::Overrideable) throw std::invalid_argument("Apply対象のPropertyが不正です");
			if (id == record.rootObjectId && std::string(schema.components.at(id).at(componentId)->GetTypeName()) == "Transform" && (key == "Position" || key == "Rotation"))
				throw std::invalid_argument("Root PlacementをApplyできません");
			Json value = item.at("Value");
			if (property->type == PropertyType::GameObjectReference)
			{
				value = SaveReference(ReferenceUuid(value, record), record);
				if (value["ReferenceType"] == "SceneObject") { remaining.push_back(item); continue; }
			}
			for (auto& object : asset["Objects"])
				if (object["ObjectId"] == id)
					for (auto& component : object["Components"])
						if (component["PrefabComponentId"] == componentId) component[key] = value;
		}
	}
	catch (const std::exception& e) { return PrefabResult::Failure("Invalid Override", record.prefabPath, e.what()); }
	AssetSchema finalSchema;
	result = InspectAsset(asset, record.prefabPath, finalSchema);
	if (!result) return result;
	result = PrefabSerializer::SaveAtomic(record.prefabPath, asset);
	if (!result) return result;
	record.overrides = std::move(remaining);
	return {};
}

PrefabResult PrefabManager::Unpack(Scene& scene, const std::string& instanceId)
{
	if (!SceneManager::GetInstance().IsEditMode()) return PrefabResult::Failure("Edit Only", "", "UnpackはEdit限定です");
	const auto found = scene.prefabInstances.find(instanceId);
	if (found == scene.prefabInstances.end()) return PrefabResult::Failure("Instance Missing", "", "Instanceが存在しません");
    if (found->second.status != "Ready") return PrefabResult::Failure("Instance Unavailable", found->second.prefabPath, "実体のないInstanceは接続解除できません");
    // 引数がRoot自身の所属文字列を参照していても、最初の解除で探索IDを失わないようコピーする。
    const std::string targetId = instanceId;
	for (auto* object : scene.GetAllGameObjects())
		if (object->GetPrefabInstanceId() == targetId)
		{
			object->SetPrefabMembership({}, {});
			for (const auto& component : object->components) component->SetPrefabComponentId({});
		}
	scene.prefabInstances.erase(found);
	return {};
}

PrefabOverridePolicy PrefabManager::GetPolicy(const Component& component, const std::string& key) const
{
	const auto* property = component.GetProperties().Find(key);
	if (!property || !HasFlag(property->flags, PropertyFlags::Serialize)) return PrefabOverridePolicy::NotOverrideable;
	const auto* owner = component.GetOwner();
	if (owner && owner->GetScene() && owner->GetScene()->IsPrefabRoot(*owner) && std::string(component.GetTypeName()) == "Transform" && (key == "Position" || key == "Rotation"))
		return PrefabOverridePolicy::RootPlacement;
	return property->policy;
}

bool PrefabManager::CanEditProperty(const Component& component, const std::string& key) const
{
	if (!component.GetOwner()->IsPrefabInstance() || !SceneManager::GetInstance().IsEditMode()) return true;
	const auto policy = GetPolicy(component, key);
	return policy == PrefabOverridePolicy::Overrideable || policy == PrefabOverridePolicy::RootPlacement;
}

bool PrefabManager::HasOverride(const Component& component, const std::string& key) const
{
	const auto* owner = component.GetOwner();
	if (!owner || !owner->GetScene()) return false;
	const auto found = owner->GetScene()->prefabInstances.find(owner->GetPrefabInstanceId());
	if (found == owner->GetScene()->prefabInstances.end()) return false;
	for (const auto& item : found->second.overrides)
		if (item["ObjectId"] == owner->GetPrefabObjectId() && item["ComponentId"] == component.GetPrefabComponentId() && item["Property"] == key) return true;
	return false;
}

void PrefabManager::NotifyUserEdited(Component& component, const std::string& key)
{
	if (!SceneManager::GetInstance().IsEditMode()) return;
	auto* owner = component.GetOwner();
	if (!owner || !owner->IsPrefabInstance() || !owner->GetScene()) return;
	const auto found = owner->GetScene()->prefabInstances.find(owner->GetPrefabInstanceId());
	if (found == owner->GetScene()->prefabInstances.end()) return;
	auto& record = found->second;
	const auto policy = GetPolicy(component, key);
	if (policy == PrefabOverridePolicy::RootPlacement)
	{
		record.rootPlacement[key] = component.GetProperties().ReadValue(key);
		return;
	}
	if (policy != PrefabOverridePolicy::Overrideable) return;
	Json value = component.GetProperties().ReadValue(key);
	const auto* property = component.GetProperties().Find(key);
	if (property->type == PropertyType::GameObjectReference) value = SaveReference(value.get<std::string>(), record);
	for (auto& item : record.overrides)
		if (item["ObjectId"] == owner->GetPrefabObjectId() && item["ComponentId"] == component.GetPrefabComponentId() && item["Property"] == key)
		{
			item["Value"] = std::move(value);
			return;
		}
	record.overrides.push_back({ {"ObjectId", owner->GetPrefabObjectId()}, {"ComponentId", component.GetPrefabComponentId()}, {"Property", key}, {"Value", value} });
}

void PrefabManager::Request(Scene& scene, PrefabOperation operation, std::string target, std::string path, int overrideIndex)
{
	mRequests.push_back({ &scene, scene.GetSceneId(), operation, std::move(target), std::move(path), overrideIndex });
}

void PrefabManager::ProcessRequests(Scene* scene)
{
	auto requests = std::move(mRequests);
	mRequests.clear();
	for (const auto& request : requests)
	{
		// 古いSceneのアドレスが再利用されても、世代が異なる編集予約は新Sceneへ適用しない。
		if (!scene || request.scene != scene || request.sceneId != scene->GetSceneId()) continue;
		if (!SceneManager::GetInstance().IsEditMode()) { mLastResult = PrefabResult::Failure("Edit Only", request.path, "編集操作はEdit限定です"); continue; }
		try
		{
			switch (request.operation)
			{
			case PrefabOperation::Create:
				if (auto* root = scene->FindGameObjectByUUID(request.target)) mLastResult = Create(*scene, *root, request.path);
				else mLastResult = PrefabResult::Failure("Object Missing", request.path, "作成元Objectが存在しません");
				break;
			case PrefabOperation::Instantiate: mLastResult = Instantiate(*scene, request.path); break;
			case PrefabOperation::Apply: mLastResult = Apply(*scene, request.target); break;
			case PrefabOperation::Revert: mLastResult = Revert(*scene, request.target); break;
			case PrefabOperation::Reload: mLastResult = Reload(*scene, request.path); break;
			case PrefabOperation::Unpack: mLastResult = Unpack(*scene, request.target); break;
			case PrefabOperation::DestroyInstance:
                if (!scene->prefabInstances.contains(request.target))
                    mLastResult = PrefabResult::Failure("Instance Missing", request.path, "Instanceが存在しません");
                else { scene->DestroyPrefabInstance(request.target); scene->Destroy(); mLastResult = {}; }
                break;
			case PrefabOperation::DeleteAsset:
				if (!std::filesystem::remove(PrefabFilePath(request.path))) mLastResult = PrefabResult::Failure("Delete Failed", request.path, "Assetを削除できません");
				else mLastResult = {};
				break;
			case PrefabOperation::DeleteInvalidOverride:
			{
				const auto found = scene->prefabInstances.find(request.target);
				if (found != scene->prefabInstances.end() && request.overrideIndex >= 0 && static_cast<std::size_t>(request.overrideIndex) < found->second.invalidOverrides.size())
					found->second.invalidOverrides.erase(found->second.invalidOverrides.begin() + request.overrideIndex);
				mLastResult = {};
				break;
			}
			}
		}
		catch (const std::exception& e) { mLastResult = PrefabResult::Failure("Operation Failed", request.path, e.what()); }
	}
}

void PrefabManager::DrawInspector(GameObject& object)
{
    if (object.GetScene()) DrawRecordInspector(*object.GetScene(), object.GetPrefabInstanceId());
}

void PrefabManager::DrawRecordInspector(Scene& ownerScene, const std::string& instanceId)
{
#ifdef _DEBUG
    Scene* scene = &ownerScene;
    const auto found = scene->prefabInstances.find(instanceId);
	if (found == scene->prefabInstances.end()) return;
	const auto& record = found->second;
	ImGui::TextWrapped("Prefab: %s", record.prefabPath.c_str());
	ImGui::Text("Status: %s", record.status.c_str());
    const bool edit = SceneManager::GetInstance().IsEditMode();
	ImGui::BeginDisabled(!edit || record.status != "Ready");
	if (ImGui::Button("Apply")) Request(*scene, PrefabOperation::Apply, record.instanceId);
	ImGui::SameLine();
	if (ImGui::Button("Revert")) Request(*scene, PrefabOperation::Revert, record.instanceId);
	ImGui::SameLine();
	if (ImGui::Button("Unpack")) Request(*scene, PrefabOperation::Unpack, record.instanceId);
    ImGui::EndDisabled();
    ImGui::BeginDisabled(!edit);
	for (std::size_t index = 0; index < record.invalidOverrides.size(); ++index)
	{
		ImGui::PushID(static_cast<int>(index));
		ImGui::TextWrapped("Invalid Override: %s", record.invalidOverrides[index].dump().c_str());
		if (ImGui::Button("Delete Invalid Override")) Request(*scene, PrefabOperation::DeleteInvalidOverride, record.instanceId, {}, static_cast<int>(index));
		ImGui::PopID();
	}
	ImGui::EndDisabled();
	ImGui::Separator();
#endif
}

void PrefabManager::DrawWindow(GameObject* selected)
{
#ifdef _DEBUG
	Scene* scene = SceneManager::GetInstance().GetCurrentScene();
	if (!scene) return;
	if (!ImGui::Begin("Prefabs")) { ImGui::End(); return; }
	static char search[128]{};
	static char createName[128] = "NewPrefab";
	ImGui::InputText("Search", search, sizeof(search));
	ImGui::InputText("Prefab Name", createName, sizeof(createName));
	const bool edit = SceneManager::GetInstance().IsEditMode();
	ImGui::BeginDisabled(!edit || !selected);
	if (ImGui::Button("Create Prefab From Selected"))
	{
		const std::string name = PrefabPathText(PrefabFilePath(createName).filename());
		Request(*scene, PrefabOperation::Create, selected->GetUUID(), "assets/Prefabs/" + name + ".prefab.json");
	}
	ImGui::EndDisabled();
	std::error_code error;
	const std::filesystem::path directory("assets/Prefabs");
	if (std::filesystem::exists(directory, error))
	{
		std::vector<std::string> files;
		for (const auto& entry : std::filesystem::directory_iterator(directory, error))
			if (entry.is_regular_file() && PrefabPathText(entry.path().filename()).ends_with(".prefab.json")) files.push_back(PrefabPathText(entry.path()));
		std::sort(files.begin(), files.end());
		for (const auto& path : files)
		{
			if (!std::string(search).empty() && path.find(search) == std::string::npos) continue;
			ImGui::PushID(path.c_str());
			ImGui::Separator();
			ImGui::TextWrapped("%s", path.c_str());
			Json asset;
			const auto result = PrefabSerializer::Load(path, asset);
			if (result)
			{
				std::size_t count = 0;
				for (const auto& object : asset["Objects"]) count += object["Components"].size();
				std::size_t instances = 0;
				for (const auto& [id, record] : scene->prefabInstances) if (NormalPath(record.prefabPath) == path) ++instances;
				ImGui::Text("Objects: %zu  Components: %zu  Instances: %zu", asset["Objects"].size(), count, instances);
			}
			else ImGui::TextWrapped("%s: %s", result.errorType.c_str(), result.message.c_str());
			ImGui::BeginDisabled(!edit);
			if (ImGui::Button("Instantiate")) Request(*scene, PrefabOperation::Instantiate, {}, path);
			ImGui::SameLine();
			if (ImGui::Button("Reload Instances")) Request(*scene, PrefabOperation::Reload, {}, path);
			ImGui::SameLine();
			if (ImGui::Button("Delete Asset")) Request(*scene, PrefabOperation::DeleteAsset, {}, path);
			ImGui::EndDisabled();
			ImGui::PopID();
		}
	}
	for (const auto& [id, record] : scene->prefabInstances)
	{
		if (record.status == "Ready") continue;
		ImGui::PushID(id.c_str());
		ImGui::Separator();
		ImGui::TextWrapped("%s: %s", record.status.c_str(), record.prefabPath.c_str());
		ImGui::TextUnformatted("Restore the asset, then reload the Scene.");
		ImGui::BeginDisabled(!edit);
		if (ImGui::Button("Delete Instance Record")) Request(*scene, PrefabOperation::DestroyInstance, id);
		ImGui::EndDisabled();
		ImGui::PopID();
	}
	if (!mLastResult)
	{
		ImGui::Separator();
		ImGui::TextWrapped("%s: %s", mLastResult.errorType.c_str(), mLastResult.message.c_str());
		ImGui::TextWrapped("Path: %s\nObject: %s\nComponent: %s\nProperty: %s", mLastResult.prefabPath.c_str(), mLastResult.objectId.c_str(), mLastResult.componentId.c_str(), mLastResult.propertyKey.c_str());
	}
	ImGui::End();
#endif
}
