#pragma once
#include <vector>
#include "SoundEvent.h"
/**
 * @brief そのフレームで発生している音イベントを管理するクラス
 */
class SoundEventSystem
{
private:
	 std::vector<SoundEventA> mSoundEvents;

public:

	static SoundEventSystem& GetInstance()
	{
		static SoundEventSystem instance;
		return instance;
	}
	 void Emit(const SoundEventA& soundEvent);
	 void Update();
};

