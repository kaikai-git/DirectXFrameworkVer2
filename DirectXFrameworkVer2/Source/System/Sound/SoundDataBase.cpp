#include "SoundDataBase.h"
#include "Asset/AssetRegistry.h"
#include "AssetSelectorGUI.h"
#include "Property/EnumUtility.h"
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
	// SoundDatabase.jsonが無い場合や項目が足りない場合に使うデフォルト値。
	//{ assetKey, baseVolume, loop, affectsGameplay, maxDistance, eventType }。
	mDefinitions[static_cast<size_t>(SELabel::Squat)] = { "SE_Squat", 1.0f, false, true, 8.0f, SoundEventType::PlayerAction };

	mDefinitions[static_cast<size_t>(SELabel::GlassCrack)] = { "SE_Grass", 1.0f, false, true, 30.0f, SoundEventType::ObjectImpact };

	mDefinitions[static_cast<size_t>(SELabel::DoorCreakA)] = { "SE_DoorCreakA", 1.0f, false, true, 30.0f, SoundEventType::Door };
	mDefinitions[static_cast<size_t>(SELabel::DoorCreakB)] = { "SE_DoorCreakB", 1.0f, false, true, 30.0f, SoundEventType::Door };
	mDefinitions[static_cast<size_t>(SELabel::DoorCreakC)] = { "SE_DoorCreakC.", 1.0f, false, true, 30.0f, SoundEventType::Door };

	mDefinitions[static_cast<size_t>(SELabel::LighterOpen)] = { "SE_LighterOpen", 1.0f, false, false, 10.0f, SoundEventType::PlayerAction };
	mDefinitions[static_cast<size_t>(SELabel::LighterClose)] = { "SE_LighterClose", 1.0f, false, false, 10.0f, SoundEventType::PlayerAction };
	mDefinitions[static_cast<size_t>(SELabel::ClockChime)] = { "SE_Clock", 1.0f, false, false, 20.0f, SoundEventType::PlayerAction };
	mDefinitions[static_cast<size_t>(SELabel::TV)] = { "SE_TV", 1.0f, true, false, 20.0f, SoundEventType::PlayerAction };
	mDefinitions[static_cast<size_t>(SELabel::LightSwitch)] = { "SE_LightSwitch", 1.0f, false, false, 30.0f, SoundEventType::PlayerAction };
	mDefinitions[static_cast<size_t>(SELabel::CuttingA)] = { "SE_CuttingA", 1.0f, false, true, 150.0f, SoundEventType::ObjectImpact };
	mDefinitions[static_cast<size_t>(SELabel::CuttingB)] = { "SE_CuttingB", 1.0f, false, true, 150.0f, SoundEventType::ObjectImpact };
	mDefinitions[static_cast<size_t>(SELabel::Discovery)] = { "SE_Discavary", 1.0f, false, false, 0.0f, SoundEventType::PlayerAction };
	mDefinitions[static_cast<size_t>(SELabel::VentCover)] = { "SE_VentCover", 1.0f, true, false, 10.0f, SoundEventType::PlayerAction };
	mDefinitions[static_cast<size_t>(SELabel::TypeWrite)] = { "SE_TypeWrite", 0.5f, true, false, 0.0f, SoundEventType::PlayerAction };

	mDefinitions[static_cast<size_t>(SELabel::TableBreak)] = { "SE_Break", 1.0f, false, true, 150.0f, SoundEventType::ObjectImpact };
	mDefinitions[static_cast<size_t>(SELabel::WomanShut)] = { "SE_WomanShut", 0.7f, false, false, 0.0f, SoundEventType::PlayerAction };
	mDefinitions[static_cast<size_t>(SELabel::Jumpscare)] = { "SE_Jumpscare", 0.72f, false, false, 0.0f, SoundEventType::PlayerAction };

}

void SoundDataBase::Init(const std::filesystem::path& filePath)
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
const SoundData& SoundDataBase::GetDefinition(SELabel label) const
{
	const size_t index = static_cast<size_t>(label);
	if (index >= mDefinitions.size())
	{
		//エラー時はダミーデータを返す
		static const SoundData InvalidDefinition{};
		return InvalidDefinition;
	}

	return mDefinitions[index];
}



void SoundDataBase::DebugWindow()
{
	if (!ImGui::Begin("サウンドデータベース###Sound Database"))
	{
		ImGui::End();
		return;
	}

	ImGui::TextUnformatted("アセットとループの変更は再起動後に反映されます。");

	for (const SELabel label : EnumUtility::GetValues<SELabel>())
	{
		const std::size_t index = static_cast<std::size_t>(label);
		ImGui::PushID(static_cast<int>(index));

		if (ImGui::CollapsingHeader(EnumUtility::GetName(label)))
		{
			DrawDefinitionGUI(label, mDefinitions[index]);
		}

		ImGui::PopID();
	}

	if (ImGui::Button("サウンドデータベースを保存"))
	{
		Save();
	}

	ImGui::SameLine();
	if (ImGui::Button("サウンドデータベースを再読み込み"))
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
	SELabel label,
	SoundData& definition)
{
	//音データを選択
	AssetSelectorGUI::Draw(
		"サウンドアセット",
		definition.assetKey,
		AssetRegistry::GetInstance().GetSoundMap(),
		"<サウンドを選択>");

	ImGui::SliderFloat("基本音量", &definition.baseVolume, 0.0f, 1.0f);
	ImGui::Checkbox("ループ再生", &definition.loop);
	ImGui::Checkbox("ゲームプレイに影響", &definition.affectsGameplay);

	//ゲームに影響しない音ならここまでを表示
	if (!definition.affectsGameplay)
	{
		return;
	}

	//以下ゲームに影響する音の設定
	ImGui::Indent();
	ImGui::DragFloat("最大到達距離", &definition.maxDistance, 0.1f, 0.0f, 1000.0f);

	if (ImGui::BeginCombo("イベントの種類", EnumUtility::GetName(definition.eventType)))
	{
		for (SoundEventType eventType : EnumUtility::GetValues<SoundEventType>())
		{
			if (ImGui::Selectable(EnumUtility::GetName(eventType), eventType == definition.eventType))
			{
				definition.eventType = eventType;
			}
		}
		ImGui::EndCombo();
	}

	ImGui::Text("現在の種類: %s", EnumUtility::GetName(definition.eventType));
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

	//すべての SoundData を順番に処理
	for (const SELabel label : EnumUtility::GetValues<SELabel>())
	{
		const SoundData& definition = mDefinitions[static_cast<std::size_t>(label)];
		root["Sounds"].push_back({
			{ "Label", EnumUtility::GetName(label) },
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

		const nlohmann::json& sounds = root["Sounds"];
		const size_t count = (std::min)(sounds.size(), mDefinitions.size());	//JSONのサウンド数と mDefinitions の要素数のうち、小さい方を取得する

		for (size_t index = 0; index < count; ++index)
		{
			SoundData& definition = mDefinitions[index];
			const nlohmann::json& soundJson = sounds[index];	//JSONの現在の1件を参照

			definition.assetKey = soundJson.value("AssetKey", definition.assetKey);
			definition.baseVolume = soundJson.value("BaseVolume", definition.baseVolume);
			definition.loop = soundJson.value("Loop", definition.loop);
			definition.affectsGameplay = soundJson.value("AffectsGameplay", definition.affectsGameplay);
			definition.maxDistance = soundJson.value("MaxDistance", definition.maxDistance);
			// 定義に無い番号が保存されていても不正な値にならないよう、定義されている値の範囲へ丸める。
			definition.eventType = EnumUtility::FromSavedValue(
				soundJson.value("EventType", static_cast<int>(definition.eventType)), definition.eventType);
		}
	}
	catch (const std::exception& exception)
	{
		std::cerr << "Failed to load sound database: "<< exception.what() << std::endl;
		return false;
	}

	return true;
}
