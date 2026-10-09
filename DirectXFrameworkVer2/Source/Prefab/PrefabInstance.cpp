#include "PrefabInstance.h"
#include <imgui.h>
#include <map>

PrefabInstance::PrefabInstance(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
}

void PrefabInstance::SetPrefabData(
	const std::string& name,
	const std::unordered_map<std::string, std::string>& map)
{
	mPrefabName = name;
	mObjectMap = map;
}

nlohmann::json PrefabInstance::SaveComponent()
{
	nlohmann::json compJson = Component::SaveComponent();
	compJson["PrefabName"] = mPrefabName;
	compJson["Objects"] = nlohmann::json::array();
	// シーンを再保存しても配列順が変わらないよう、LocalId順にそろえる。
	const std::map<std::string, std::string> sortedObjectMap(mObjectMap.begin(), mObjectMap.end());
	for (const auto& [localId, uuid] : sortedObjectMap)
	{
		compJson["Objects"].push_back({ { "LocalId", localId }, { "Uuid", uuid } });
	}
	return compJson;
}

void PrefabInstance::LoadComponent(const nlohmann::json& compJson)
{
	mPrefabName.clear();
	mObjectMap.clear();
	if (!compJson.is_object())
	{
		return;
	}

	Component::LoadComponent(compJson);
	const auto nameIt = compJson.find("PrefabName");
	if (nameIt != compJson.end() && nameIt->is_string())
	{
		mPrefabName = nameIt->get<std::string>();
	}

	const auto objectsIt = compJson.find("Objects");
	if (objectsIt == compJson.end() || !objectsIt->is_array())
	{
		return;
	}

	for (const auto& objectData : *objectsIt)
	{
		if (!objectData.is_object())
		{
			continue;
		}
		const auto localIdIt = objectData.find("LocalId");
		const auto uuidIt = objectData.find("Uuid");
		if (localIdIt == objectData.end() || uuidIt == objectData.end() ||
			!localIdIt->is_string() || !uuidIt->is_string())
		{
			continue;
		}
		const std::string localId = localIdIt->get<std::string>();
		const std::string uuid = uuidIt->get<std::string>();
		if (!localId.empty() && !uuid.empty())
		{
			mObjectMap[localId] = uuid;
		}
	}
}

void PrefabInstance::DebugComponent()
{
	ImGui::Text("Prefab Name: %s", mPrefabName.c_str());
	ImGui::Text("Object Count: %zu", mObjectMap.size());
}
