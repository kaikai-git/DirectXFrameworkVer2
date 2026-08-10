#include "SoundEventSystem.h"
#include "SoundManager.h"

void SoundEventSystem::Emit(const SoundEventA& soundEvent)
{
	mSoundEvents.emplace_back(soundEvent);
}

void SoundEventSystem::Update()
{
	for (const SoundEventA& soundEvent : mSoundEvents)
	{
		SoundManager::GetInstance().PlaySE(soundEvent.seLavel);
	}

	mSoundEvents.clear();
}
