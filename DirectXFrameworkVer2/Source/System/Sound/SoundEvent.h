#pragma once
#include <SimpleMath.h>
#include "XAudio2Backend.h"

struct SoundEventA
{
	DirectX::SimpleMath::Vector3 position = DirectX::SimpleMath::Vector3::Zero;	//音源の位置
	float loudness = 1.0f;		//音の聞こえる範囲
	float volume = 1.0f;		//音量

	SE_LABEL seLavel = SE_LABEL::MAX;	//鳴らすSE
};
class SoundEvent
{
};

