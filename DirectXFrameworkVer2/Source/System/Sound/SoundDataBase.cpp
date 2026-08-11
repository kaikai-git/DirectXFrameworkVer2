#include "SoundDataBase.h"
#include "Asset/AssetRegistry.h"
#include <imgui.h>
#include <nlohmann/json.hpp>
#include <algorithm>
#include <fstream>
#include <iostream>
#include <iterator>

SoundDataBase& SoundDataBase::GetInstance()
{
	static SoundDataBase instance;
	return instance;
}

SoundDataBase::SoundDataBase()
{
	mDefinitions[static_cast<size_t>(SE_LABEL::Squat)] = {
		"SE_Squat",
		1.0f,  // baseVolume
		false, // loop
		true,  // isInteractSound
		8.0f,  // maxDistance
		SoundEventType::PlayerAction };

	mDefinitions[static_cast<size_t>(SE_LABEL::WALK)] = {
		"SE_Walk", 1.0f, false, true, 20.0f, SoundEventType::Footstep };
}

void SoundDataBase::Initialize(const std::filesystem::path& filePath)
{
	mFilePath = filePath;
	Load();
}

/**
 * @brief SEの種類から音の詳細データを返す
 *
 * @param label
 * @return
 */
const SoundDefinition& SoundDataBase::GetDefinition(SE_LABEL label) const
{
	const size_t index = static_cast<size_t>(label);
	if (index >= mDefinitions.size())
	{
		//エラー時はダミーデータを返す
		static const SoundDefinition invalidDefinition{};
		return invalidDefinition;
	}

	return mDefinitions[index];
}

const char* SoundDataBase::GetLabelName(SE_LABEL label)
{
	switch (label)
	{
	case SE_LABEL::Squat: return "Squat";
	case SE_LABEL::WALK:  return "Walk";
	default:              return "Unknown";
	}
}

const char* SoundDataBase::GetEventTypeName(SoundEventType eventType)
{
	switch (eventType)
	{
	case SoundEventType::Footstep:     return "Footstep";
	case SoundEventType::Running:      return "Running";
	case SoundEventType::ObjectImpact: return "Object Impact";
	case SoundEventType::Door:         return "Door";
	case SoundEventType::PlayerAction: return "Player Action";
	default:                           return "Unknown";
	}
}

void SoundDataBase::DebugWindow()
{
	if (!ImGui::Begin("Sound Database"))
	{
		ImGui::End();
		return;
	}

	ImGui::TextUnformatted("Asset and Loop changes are applied after restart.");

	for (size_t index = 0; index < mDefinitions.size(); ++index)
	{
		ImGui::PushID(static_cast<int>(index));

		const SE_LABEL label = static_cast<SE_LABEL>(index);
		if (ImGui::CollapsingHeader(GetLabelName(label)))
		{
			DrawDefinitionGUI(label, mDefinitions[index]);
		}

		ImGui::PopID();
	}

	if (ImGui::Button("Save Sound Database"))
	{
		Save();
	}

	ImGui::SameLine();
	if (ImGui::Button("Reload Sound Database"))
	{
		Load();
	}

	ImGui::End();
}

/**
 * @brief GUIには全項目で共通する設定(音声アセット,基準音量
 * ,ループ,ゲーム内に影響するかを常に表示
 * isInteractSoundが有効な場合だけ、ゲーム用設定を表示
 * @param label
 * @param definition
 */
void SoundDataBase::DrawDefinitionGUI(
	SE_LABEL label,
	SoundDefinition& definition)
{
	const char* preview = definition.assetKey.empty()? "<Select Sound>" : definition.assetKey.c_str();

	//音データを選択
	if (ImGui::BeginCombo("Sound Asset", preview))
	{
		for (const auto& [assetKey, path] :AssetRegistry::GetInstance().GetSoundMap())
		{
			const bool selected = definition.assetKey == assetKey;
			if (ImGui::Selectable(assetKey.c_str(), selected))
			{
				definition.assetKey = assetKey;
			}

			if (selected)
			{
				ImGui::SetItemDefaultFocus();
			}
		}
		ImGui::EndCombo();
	}

	ImGui::SliderFloat("Base Volume", &definition.baseVolume, 0.0f, 1.0f);
	ImGui::Checkbox("Loop", &definition.loop);
	ImGui::Checkbox("Affects Gameplay", &definition.affectsGameplay);

	if (!definition.affectsGameplay)
	{
		return;
	}

	ImGui::Indent();
	ImGui::DragFloat("Max Distance", &definition.maxDistance, 0.1f, 0.0f, 1000.0f);

	int eventTypeIndex = static_cast<int>(definition.eventType);	//SoundEventType を int に変換
	//todo 修正
	const char* eventTypeNames[] = {
		"Footstep", "Running", "Object Impact", "Door", "Player Action" };//ンボボックスに表示する名前一覧

	if (ImGui::Combo(
		"Event Type",
		&eventTypeIndex,
		eventTypeNames,
		static_cast<int>(std::size(eventTypeNames))))
	{
		definition.eventType = static_cast<SoundEventType>(eventTypeIndex);
	}

	ImGui::Text("Current Type: %s", GetEventTypeName(definition.eventType));
	ImGui::Unindent();
}

bool SoundDataBase::Save() const
{
	if (mFilePath.empty())
	{
		return false;
	}

	std::error_code errorCode;

	//親フォルダがない場合作成
	if (!mFilePath.parent_path().empty())
	{
		std::filesystem::create_directories(mFilePath.parent_path(), errorCode);
		if (errorCode)
		{
			std::cerr << "Failed to create sound database directory: "
				<< errorCode.message() << std::endl;
			return false;
		}
	}

	nlohmann::json root;
	root["Version"] = 1;
	root["Sounds"] = nlohmann::json::array();

	//すべての SoundDefinition を順番に処理
	for (size_t index = 0; index < mDefinitions.size(); ++index)
	{
		const SoundDefinition& definition = mDefinitions[index];
		root["Sounds"].push_back({
			{ "Label", GetLabelName(static_cast<SE_LABEL>(index)) },
			{ "AssetKey", definition.assetKey },
			{ "BaseVolume", definition.baseVolume },
			{ "Loop", definition.loop },
			{ "AffectsGameplay", definition.affectsGameplay },
			{ "MaxDistance", definition.maxDistance },
			{ "EventType", static_cast<int>(definition.eventType) }
		});
	}

	std::ofstream file(mFilePath);	//mFilePath のファイルを出力用として開く
	if (!file)
	{
		return false;
	}

	file << root.dump(4);	//JSONを書き込み
	return file.good();
}

/**
 * @brief JSONファイルに保存されているサウンド設定を読み込んで、mDefinitions に反映する
 *
 * @return 
 */
bool SoundDataBase::Load()
{
	if (mFilePath.empty() || !std::filesystem::exists(mFilePath))
	{
		return false;
	}

	try
	{
		std::ifstream file(mFilePath);
		nlohmann::json root;			//JSONデータを格納する変数
		file >> root;					//値を格納

		if (!root.contains("Sounds") || !root["Sounds"].is_array())
		{
			return false;
		}

		const auto& sounds = root["Sounds"];
		const size_t count = (std::min)(sounds.size(), mDefinitions.size());	//JSONのサウンド数と mDefinitions の要素数のうち、小さい方を取得する

		for (size_t index = 0; index < count; ++index)
		{
			SoundDefinition& definition = mDefinitions[index];
			const auto& soundJson = sounds[index];	//JSONの現在の1件を参照

			definition.assetKey = soundJson.value("AssetKey", definition.assetKey);
			definition.baseVolume = soundJson.value("BaseVolume", definition.baseVolume);
			definition.loop = soundJson.value("Loop", definition.loop);
			definition.affectsGameplay = soundJson.value("AffectsGameplay", definition.affectsGameplay);
			definition.maxDistance = soundJson.value("MaxDistance", definition.maxDistance);
			definition.eventType = static_cast<SoundEventType>(soundJson.value("EventType", static_cast<int>(definition.eventType)));
		}
	}
	catch (const std::exception& exception)
	{
		std::cerr << "Failed to load sound database: "<< exception.what() << std::endl;
		return false;
	}

	return true;
}
