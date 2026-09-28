#pragma once
#include <vector>
#include "SoundEmitRequest.h"
#include "ResolvedSoundEvent.h"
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
		const ResolvedSoundEvent& soundEvent,
		const DirectX::SimpleMath::Vector3& listenerPosition) const;

	std::vector<ISoundObserver*> mObservers;
	std::vector<ResolvedSoundEvent> mSoundEvents;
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

	void Emit(const SoundEmitRequest& soundEvent);
	void Update(float deltaTime);
	/** @brief 旧Runtimeの音イベントと可視化を消し、次回Playでの再生や参照を防ぐ */
	void Clear();
};

