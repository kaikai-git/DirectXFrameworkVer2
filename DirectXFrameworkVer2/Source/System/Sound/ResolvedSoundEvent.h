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
	float volumeMultiplier = 1.0f;			//再生時に基準音量へ掛ける倍率
	float maxDistance = 0.0f;				//音が届く最大距離
	bool affectsGameplay = false;			//ゲーム内のNPCや仕組みに影響する音か
	SoundEventType type = SoundEventType::Footstep;
	GameObject* source = nullptr;
};
