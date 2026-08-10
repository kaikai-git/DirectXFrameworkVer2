#include "SoundEventSystem.h"
#include "SoundManager.h"
#include "SceneManager.h"
#include "GameObject.h"
#include "Transform.h"
#include <algorithm>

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
	Transform* listenerTransform = nullptr;

	if (Scene* scene = SceneManager::GetInstance().GetCurrentScene())
	{
		if (GameObject* player = scene->FindGameObject("Player"))
		{
			listenerTransform = player->GetComponent<Transform>();
		}
	}

	for (const SoundEventA& soundEvent : mSoundEvents)
	{
		if (soundEvent.seLabel != SE_LABEL::MAX)
		{
			float playbackVolume = std::clamp(soundEvent.volume, 0.0f, 1.0f);

			if (listenerTransform)
			{
				playbackVolume = CalculateAttenuatedVolume(
					soundEvent,
					listenerTransform->GetWorldPosition());
			}

			if (playbackVolume > 0.0001f)
			{
				SoundManager::GetInstance().PlaySE(
					soundEvent.seLabel,
					playbackVolume);
			}
		}
	}
	mSoundVisualizer.Update(deltaTime);

	
	mSoundEvents.clear();
}


//距離減衰を行うクラス。別のクラスにあとから映す
float SoundEventSystem::CalculateAttenuatedVolume(
	const SoundEventA& soundEvent,
	const DirectX::SimpleMath::Vector3& listenerPosition) const
{
	const float baseVolume = std::clamp(soundEvent.volume, 0.0f, 1.0f);

	// maxDistanceが0以下のイベントは距離減衰を使用しない。
	if (soundEvent.maxDistance <= 0.0f)
	{
		return baseVolume;
	}

	const float distance =
		(listenerPosition - soundEvent.position).Length();

	if (distance >= soundEvent.maxDistance)
	{
		return 0.0f;
	}

	const float normalizedDistance = std::clamp(
		distance / soundEvent.maxDistance,
		0.0f,
		1.0f);

	// 遠距離では小さく、接近時に音量変化が分かりやすい二次減衰。
	const float distanceAttenuation = 1.0f - normalizedDistance;
	const float curvedAttenuation =
		distanceAttenuation * distanceAttenuation;

	return baseVolume * curvedAttenuation;
}


