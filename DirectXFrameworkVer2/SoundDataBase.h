#pragma once
#include <string>
#include "XAudio2Backend.h"
#include <array>

enum class SoundEventType
{
	FOOT_STEP,
	PlayerAction
};

/**
 * @brief 音1種類分の設定
 */
struct SoundDefinition
{
	std::string assetKey;			//AssetRegistryへ登録されたWAVキー(音データのファイル名)

	float baseVolume = 1.0f;		//実際に再生するときの基準音
	bool loop = false;				//ループ
	bool affectsGameplay = false;	//ゲーム内のNPCや仕組みに影響する音か

	//以下はaffectsGameplayが有効の場合に使用
	float maxDistance = 10.0f;								//最大距離
	SoundEventType eventType =SoundEventType::FOOT_STEP;	//音の種類
};

/**
 * @brief ゲームに影響するSEの設定
 */
class SoundDataBase
{
private:
	std::array<SoundDefinition, static_cast<size_t>(SE_LABEL::MAX)> mDefinitions;


public:
	static SoundDataBase& GetInstance();

	const SoundDefinition& GetDefinition(SE_LABEL label) const;

	void DebugWindow();

	void DrawDefinitionGUI(SE_LABEL label, SoundDefinition& definition);


};

