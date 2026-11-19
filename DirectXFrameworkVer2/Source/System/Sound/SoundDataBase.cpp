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
	//デフォルト値
	mDefinitions[static_cast<size_t>(SELabel::Squat)] = {
	"SE_Squat",
	1.0f,  // baseVolume
	false, // loop
	true,  // isInteractSound
	8.0f,  // maxDistance
	SoundEventType::PlayerAction };

	//投げたボトルが割れた位置から発生し、敵の調査対象になる音
	mDefinitions[static_cast<size_t>(SELabel::GlassCrack)] = {
	"SE_Grass",
	1.0f,
	false,
	true,
	30.0f,
	SoundEventType::ObjectImpact };

	// ドア移動中の軋みを複数の短いSEでつなぎ、NPCにもドア音として通知する。
	mDefinitions[static_cast<size_t>(SELabel::DoorCreakA)] = {
	"SE_DoorCreakA",
	1.0f,
	false,
	true,
	30.0f,
	SoundEventType::Door };

	mDefinitions[static_cast<size_t>(SELabel::DoorCreakB)] = {
	"SE_DoorCreakB",
	1.0f,
	false,
	true,
	30.0f,
	SoundEventType::Door };

	mDefinitions[static_cast<size_t>(SELabel::DoorCreakC)] = {
	"SE_DoorCreakC.",
	1.0f,
	false,
	true,
	30.0f,
	SoundEventType::Door };

	// 設定ファイルに新しい項目がまだ無い場合も、点火と消火の音源を読み込めるようにする。
	mDefinitions[static_cast<size_t>(SELabel::LighterOpen)] = {
		"SE_LighterOpen", 1.0f, false, false, 10.0f, SoundEventType::PlayerAction };
	mDefinitions[static_cast<size_t>(SELabel::LighterClose)] = {
		"SE_LighterClose", 1.0f, false, false, 10.0f, SoundEventType::PlayerAction };
	// 設定ファイルがない場合は演出音だけにし、敵への通知は設定ファイル側で選べるようにする。
	mDefinitions[static_cast<size_t>(SELabel::ClockChime)] = {
		"SE_Clock", 1.0f, false, false, 20.0f, SoundEventType::PlayerAction };
	// 画面が点いている間だけ同じVoiceを鳴らし、消灯時に発生元を指定して停止する。
	mDefinitions[static_cast<size_t>(SELabel::TV)] = {
		"SE_TV", 1.0f, true, false, 20.0f, SoundEventType::PlayerAction };
	// 設定ファイルが無い場合は演出音だけにする。敵へ通知する設定にした場合は、スイッチ付近にだけ届く範囲にする。
	mDefinitions[static_cast<size_t>(SELabel::LightSwitch)] = {
		"SE_LightSwitch", 1.0f, false, false, 30.0f, SoundEventType::PlayerAction };
	// 調理中の敵の居場所をプレイヤーが音で知れるよう、敵の足音と同じく距離で減衰させる。
	// 距離減衰はゲームに影響する音にだけ掛かるため有効にするが、鳴らした敵自身の聴覚は自分の音を無視する。
	mDefinitions[static_cast<size_t>(SELabel::CuttingA)] = {
		"SE_CuttingA", 1.0f, false, true, 150.0f, SoundEventType::ObjectImpact };
	mDefinitions[static_cast<size_t>(SELabel::CuttingB)] = {
		"SE_CuttingB", 1.0f, false, true, 150.0f, SoundEventType::ObjectImpact };
	// 見つかったことをプレイヤーへ知らせる演出音なので、距離で減衰させず、敵の聴覚にも届けない。
	mDefinitions[static_cast<size_t>(SELabel::Discovery)] = {
		"SE_Discavary", 1.0f, false, false, 0.0f, SoundEventType::PlayerAction };
	// 取り外しにかかる秒数は通気口ごとに変えられるため、音源より長く調べ続けても途切れないようループさせ、
	// 手を離した時や外れた時に発生元を指定して停止する。
	mDefinitions[static_cast<size_t>(SELabel::VentCover)] = {
		"SE_VentCover", 1.0f, true, false, 10.0f, SoundEventType::PlayerAction };
	// 長い文章でも文字送りの間だけ継続できるようループさせ、停止はUITextの再生状態に合わせる。
	// 独白を読ませるための音なので、距離減衰や敵の聴覚への通知は行わない。
	mDefinitions[static_cast<size_t>(SELabel::TypeWrite)] = {
		"SE_TypeWrite", 0.5f, true, false, 0.0f, SoundEventType::PlayerAction };

	//mDefinitions[static_cast<size_t>(SELabel::Walk)] = {
	//	"SE_Walk", 1.0f, false, true, 20.0f, SoundEventType::Footstep };

	//mDefinitions[static_cast<size_t>(SELabel::EnemyWalk)] = {
	//	"SE_Walk", 1.0f, false, true, 20.0f, SoundEventType::Footstep };

	//mDefinitions[static_cast<size_t>(SELabel::EnemyDash)] = {
	//	"SE_Run", 1.0f, false, true, 30.0f, SoundEventType::Running };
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
	if (!ImGui::Begin("Sound Database"))
	{
		ImGui::End();
		return;
	}

	ImGui::TextUnformatted("Asset and Loop changes are applied after restart.");

	for (size_t index = 0; index < mDefinitions.size(); ++index)
	{
		ImGui::PushID(static_cast<int>(index));

		const SELabel label = static_cast<SELabel>(index);
		if (ImGui::CollapsingHeader(EnumUtility::GetName(label)))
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
	SELabel label,
	SoundData& definition)
{
	//音データを選択
	AssetSelectorGUI::Draw(
		"Sound Asset",
		definition.assetKey,
		AssetRegistry::GetInstance().GetSoundMap(),
		"<Select Sound>");

	ImGui::SliderFloat("Base Volume", &definition.baseVolume, 0.0f, 1.0f);
	ImGui::Checkbox("Loop", &definition.loop);
	ImGui::Checkbox("Affects Gameplay", &definition.affectsGameplay);

	//ゲームに影響しない音ならここまでを表示
	if (!definition.affectsGameplay)
	{
		return;
	}

	//以下ゲームに影響する音の設定
	ImGui::Indent();
	ImGui::DragFloat("Max Distance", &definition.maxDistance, 0.1f, 0.0f, 1000.0f);

	if (ImGui::BeginCombo("Event Type", EnumUtility::GetName(definition.eventType)))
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

	ImGui::Text("Current Type: %s", EnumUtility::GetName(definition.eventType));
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
	for (size_t index = 0; index < mDefinitions.size(); ++index)
	{
		const SoundData& definition = mDefinitions[index];
		root["Sounds"].push_back({
			{ "Label", EnumUtility::GetName(static_cast<SELabel>(index)) },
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
			SoundData& definition = mDefinitions[index];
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
