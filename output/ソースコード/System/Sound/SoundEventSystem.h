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

	/**
	 * @brief 足音の間隔を計測し、間隔が経過していれば足音を発生させる
	 * @param timer 次の足音までの残り時間。足音を鳴らすと間隔の値へ戻す
	 * @param deltaTime 前フレームからの経過時間
	 * @param interval 足音の間隔
	 * @param position 音源の位置
	 * @param seLabel 鳴らす足音のSE
	 * @param source 発生源のゲームオブジェクト
	 */
	void EmitFootstepIfDue(
		float& timer,
		float deltaTime,
		float interval,
		const DirectX::SimpleMath::Vector3& position,
		SELabel seLabel,
		GameObject* source);

	void Update(float deltaTime);
	/** @brief 旧Runtimeの音イベントと可視化を消し、次回Playでの再生や参照を防ぐ */
	void Clear();
};

