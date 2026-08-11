#pragma once

#include <SimpleMath.h>
#include "SoundTypes.h"

class GameObject;

/**
 * @brief データベース適用後のイベント
 */
struct ResolvedSoundEvent
{
	DirectX::SimpleMath::Vector3 position =
		DirectX::SimpleMath::Vector3::Zero;	//音源の位置
	SE_LABEL seLabel = SE_LABEL::MAX;		//鳴らすSE
	float playbackVolume = 1.0f;				//基準音量とイベント倍率を適用済み
	float maxDistance = 0.0f;				//音が届く最大距離
	bool affectsGameplay = false;			//ゲーム内のNPCや仕組みに影響する音か
	SoundEventType type = SoundEventType::Footstep;
	GameObject* source = nullptr;
};
