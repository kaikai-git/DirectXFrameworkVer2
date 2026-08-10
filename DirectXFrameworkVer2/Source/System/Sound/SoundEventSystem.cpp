#include "SoundEventSystem.h"
#include "SoundManager.h"

SoundEventSystem::SoundEventSystem()
{
	AddObserver(&mSoundVisualizer);
}


void SoundEventSystem::AddObserver(ISoundObserver* observer)
{
	if (!observer)
	{
		return;
	}

	mObservers.emplace_back(observer);
}

void SoundEventSystem::Emit(const SoundEventA& soundEvent)
{
	mSoundEvents.emplace_back(soundEvent);

	for (ISoundObserver* observer : mObservers)
	{
		if (observer)
		{
			observer->OnSoundEmitted(soundEvent);
		}
	}

}

void SoundEventSystem::Update(float deltaTime)
{
	for (const SoundEventA& soundEvent : mSoundEvents)
	{
		if (soundEvent.seLavel != SE_LABEL::MAX)
		{
			SoundManager::GetInstance().PlaySE(soundEvent.seLavel);
		}
	}

	//おぶざーば
	for (ISoundObserver* observer : mObservers)
	{
		if (observer)
		{
			observer->Update(deltaTime);
		}
	}

	mSoundEvents.clear();
}


