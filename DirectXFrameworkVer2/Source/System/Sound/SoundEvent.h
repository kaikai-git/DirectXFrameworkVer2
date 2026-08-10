#pragma once
#include <SimpleMath.h>
#include "XAudio2Backend.h"
enum class SoundEventType
{
	Footstep,
	Running,
	ObjectImpact,
	Door,
	PlayerVoice
};

struct SoundEventA
{
	DirectX::SimpleMath::Vector3 position = DirectX::SimpleMath::Vector3::Zero;	//音源の位置
	float loudness = 1.0f;		//音の聞こえる範囲

	SE_LABEL seLavel = SE_LABEL::MAX;	//鳴らすSE



	float maxDistance = 10.0f; // 音が届く最大距離
	float volume = 1.0f;       // 実際の再生音量
	SoundEventType type = SoundEventType::Footstep;

	//GameObject* source = nullptr;
};
class SoundEvent
{
};

