#pragma once

#include <SimpleMath.h>
#include "XAudio2Backend.h"

class GameObject;

enum class SoundEventType
{
	Footstep,
	Running,
	ObjectImpact,
	Door,
	PlayerAction
};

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
