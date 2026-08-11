#pragma once
#include <vector>
#include "SoundEvent.h"
#include "ISoundObserver.h"
#include "SoundVisualizer.h"


/**
 * @brief そのフレームで発生している音イベントを管理するシングルトンクラス
 */
class SoundEventSystem
{
private:
	SoundEventSystem();
	float CalculateAttenuatedVolume(
		const SoundEvent& soundEvent,
		const DirectX::SimpleMath::Vector3& listenerPosition) const;

	std::vector<ISoundObserver*> mObservers;
	std::vector<SoundEvent> mSoundEvents;
	SoundVisualizer mSoundVisualizer;
public:
	SoundEventSystem(const SoundEventSystem&) = delete;
	SoundEventSystem& operator=(const SoundEventSystem&) = delete;

	static SoundEventSystem& GetInstance()
	{
		static SoundEventSystem instance;
		return instance;
	}

	void AddObserver(ISoundObserver* observer);
	void RemoveObserver(ISoundObserver* observer);

	void Emit(const SoundEvent& soundEvent);
	void Update(float deltaTime);
};

