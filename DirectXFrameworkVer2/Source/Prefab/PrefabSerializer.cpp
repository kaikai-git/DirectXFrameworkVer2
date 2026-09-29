#include "PrefabSerializer.h"
#include "PrefabPath.h"
#include <Windows.h>
#include <atomic>
#include <filesystem>
#include <fstream>
#include <set>

nlohmann::json PrefabInstanceRecord::Serialize() const
{
	return { {"PrefabPath", prefabPath}, {"InstanceId", instanceId}, {"RootObjectId", rootObjectId},
		{"ObjectUuidMap", objectUuidMap}, {"RootPlacement", rootPlacement}, {"Overrides", overrides},
		{"InvalidOverrides", invalidOverrides}, {"StructureSignature", structureSignature},
		{"NonReloadableDataSignature", nonReloadableDataSignature}, {"Status", status}, {"RuntimeCreated", runtimeCreated} };
}

PrefabInstanceRecord PrefabInstanceRecord::Deserialize(const nlohmann::json& data)
{
	PrefabInstanceRecord record;
	record.prefabPath = data.at("PrefabPath").get<std::string>();
	record.instanceId = data.at("InstanceId").get<std::string>();
	record.rootObjectId = data.value("RootObjectId", "");
	record.objectUuidMap = data.at("ObjectUuidMap").get<std::map<std::string, std::string>>();
	record.rootPlacement = data.value("RootPlacement", nlohmann::json::object());
	record.overrides = data.value("Overrides", nlohmann::json::array());
	record.invalidOverrides = data.value("InvalidOverrides", nlohmann::json::array());
	record.structureSignature = data.value("StructureSignature", "");
	record.nonReloadableDataSignature = data.value("NonReloadableDataSignature", "");
	record.status = data.value("Status", "Ready");
	record.runtimeCreated = data.value("RuntimeCreated", false);
	if (record.instanceId.empty() || !record.overrides.is_array() || !record.invalidOverrides.is_array())
		throw std::invalid_argument("Prefab Instance Recordの形式が不正です");
	return record;
}

PrefabResult PrefabSerializer::Validate(const nlohmann::json& asset, const std::string& path)
{
	try
	{
		if (!asset.at("PrefabVersion").is_number_integer() || asset.at("PrefabVersion").get<int>() != 1) return PrefabResult::Failure("Unsupported Version", path, "PrefabVersionは1のみ対応します");
		const auto root = asset.at("RootObjectId").get<std::string>();
		const auto& objects = asset.at("Objects");
		if (!objects.is_array() || objects.empty()) throw std::invalid_argument("Objectsが空です");
		std::map<std::string, std::string> parents;
		std::set<std::string> componentIds;
		for (const auto& object : objects)
		{
			const auto id = object.at("ObjectId").get<std::string>();
			const auto parent = object.at("ParentObjectId").get<std::string>();
			if (id.empty() || !parents.emplace(id, parent).second) throw std::invalid_argument("ObjectIdが空または重複しています");
			if (!object.at("Space").is_number_integer() || object.at("Space").get<int>() != 0) throw std::invalid_argument("World以外のPrefabには対応しません");
			if (object.contains("Uuid") || object.contains("InstanceId") || object.contains("PrefabInstanceId") || object.contains("PrefabPath")) throw std::invalid_argument("AssetへScene固有IDを保存できません");
			if (!object.at("Active").is_boolean() || !object.at("Layer").is_number_integer() || !object.at("Tag").is_number_integer())
				throw std::invalid_argument("GameObject基本情報の形式が不正です");
			const auto& components = object.at("Components");
			if (!components.is_array()) throw std::invalid_argument("Componentsの形式が不正です");
			int transformCount = 0;
			for (const auto& component : components)
			{
				const auto componentId = component.at("PrefabComponentId").get<std::string>();
				const auto type = component.at("Type").get<std::string>();
				if (componentId.empty() || !componentIds.insert(componentId).second || type.empty()) throw std::invalid_argument("ComponentIdが空・重複、またはTypeが不正です");
				if (!component.at("Enable").is_boolean()) throw std::invalid_argument("Component Enableの形式が不正です");
				if (type == "Transform") ++transformCount;
			}
			if (transformCount != 1) throw std::invalid_argument("World ObjectにはTransformが1つ必要です");
		}
		if (!parents.contains(root) || !parents.at(root).empty()) throw std::invalid_argument("RootObjectIdが不正です");
		for (const auto& [id, parent] : parents)
		{
			std::set<std::string> visited;
			std::string current = id;
			// 全Objectが同じRootへ到達することを確認し、循環や別Rootを構築前に拒否する。
			while (current != root)
			{
				if (!visited.insert(current).second || !parents.contains(current) || parents.at(current).empty())
					throw std::invalid_argument("Hierarchyに循環またはRoot以外の独立Objectがあります");
				current = parents.at(current);
			}
		}
		return {};
	}
	catch (const std::exception& e) { return PrefabResult::Failure("Invalid Prefab", path, e.what()); }
}

PrefabResult PrefabSerializer::Load(const std::string& path, nlohmann::json& asset)
{
	try
	{
		std::ifstream stream(PrefabFilePath(path));
		if (!stream) return PrefabResult::Failure("Missing Prefab", path, "Prefab Assetを開けません");
		stream >> asset;
		return Validate(asset, path);
	}
	catch (const std::exception& e) { return PrefabResult::Failure("Invalid Prefab", path, e.what()); }
}

PrefabResult PrefabSerializer::SaveAtomic(const std::string& path, const nlohmann::json& asset)
{
	const auto validation = Validate(asset, path);
	if (!validation) return validation;
	static std::atomic<unsigned long long> sequence{ 0 };
	const auto destination = PrefabFilePath(path);
	const auto temporary = std::filesystem::path(destination.wstring() + L".tmp." + std::to_wstring(GetCurrentProcessId()) + L"." + std::to_wstring(++sequence));
	try
	{
		if (!destination.parent_path().empty()) std::filesystem::create_directories(destination.parent_path());
		std::ofstream stream(temporary, std::ios::binary | std::ios::trunc);
		if (!stream) throw std::runtime_error("一時ファイルを作成できません");
		stream << asset.dump(4);
		stream.flush();
		if (!stream) throw std::runtime_error("一時ファイルの書き込みに失敗しました");
		stream.close();
		if (stream.fail()) throw std::runtime_error("一時ファイルを閉じられません");
		nlohmann::json readBack;
		const auto result = Load(PrefabPathText(temporary), readBack);
		if (!result || readBack != asset) throw std::runtime_error("保存内容の検証に失敗しました");
		// 置換の成功まで元ファイルを残し、Apply失敗時のOverrideを安全に保持できるようにする。
		if (!MoveFileExW(temporary.c_str(), destination.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
			throw std::runtime_error("Prefab Assetの置換に失敗しました");
		return {};
	}
	catch (const std::exception& e)
	{
		std::error_code ignored;
		std::filesystem::remove(temporary, ignored);
		return PrefabResult::Failure("Save Failed", path, e.what());
	}
}
