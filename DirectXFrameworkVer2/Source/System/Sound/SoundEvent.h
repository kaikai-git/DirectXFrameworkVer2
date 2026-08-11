#pragma once

#include <SimpleMath.h>
#include "SoundTypes.h"

class GameObject;



struct SoundEvent
{
	DirectX::SimpleMath::Vector3 position = DirectX::SimpleMath::Vector3::Zero;	//音源の位置
	SE_LABEL seLabel = SE_LABEL::MAX;	//鳴らすSE
	float volume = 1.0f;				// 実際の再生音量
	float maxDistance = 0.0f;		// 音が届く最大距離
	bool affectsGameplay = false;
	SoundEventType type = SoundEventType::Footstep;
	GameObject* source = nullptr;
};
