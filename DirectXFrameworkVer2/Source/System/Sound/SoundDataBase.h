#pragma once

#include <array>
#include <filesystem>
#include <string>
#include "SoundTypes.h"

/**
 * @brief 音の種類に対する永続的な設定
 */
struct SoundData
{
	std::string assetKey;									//AssetRegistryへ登録されたWAVキー(音データのファイル名)
	float baseVolume = 1.0f;								//実際に再生するときの基準音　音の調整用
	bool loop = false;										//ループ
	bool affectsGameplay = false;							//ゲーム内のNPCや仕組みに影響する音か

	//以下はaffectsGameplayが有効の場合に使用
	float maxDistance = 10.0f;								//最大距離
	SoundEventType eventType = SoundEventType::Footstep;			//音の種類
};

/**
 * @brief ゲームに影響するSEの設定
 */
class SoundDataBase
{
public:
	static SoundDataBase& GetInstance();

	void Init(const std::filesystem::path& filePath = "assets/Sound/SoundDatabase.json");

	const SoundData& GetDefinition(SELabel label) const;
	void DebugWindow();
	bool Save() const;
	bool Load();

private:
	SoundDataBase();

	void DrawDefinitionGUI(SELabel label, SoundData& definition);

	std::array<SoundData, static_cast<size_t>(EnumUtility::GetCount<SELabel>())> mDefinitions;
	std::filesystem::path mFilePath;
};
