#pragma once
#include <vector>
#include "SoundEvent.h"
/**
 * @brief そのフレームで発生している音イベントを管理するクラス
 */
class SoundEventSystem
{
private:
	std::vector<SoundEvent> mSoundEvents;

public:
	static void Emit(SoundEventA soundEvent);
};

