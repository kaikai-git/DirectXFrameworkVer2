#include "SoundEventSystem.h"
#include "SoundManager.h"
#include "SoundDataBase.h"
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

	if (std::find(mObservers.begin(), mObservers.end(), observer)
		!= mObservers.end())
	{
		return;
	}

	mObservers.emplace_back(observer);
}


void SoundEventSystem::RemoveObserver(ISoundObserver* observer)
{
	if (!observer)
	{
		return;
	}

	std::erase(mObservers, observer);
}

void SoundEventSystem::EmitFootstepIfDue(
	float& timer,
	float deltaTime,
	float interval,
	const DirectX::SimpleMath::Vector3& position,
	SELabel seLabel,
	GameObject* source)
{
	timer -= deltaTime;
	if (timer > 0.0f)
	{
		return;
	}

	//足音を鳴らす
	SoundEmitRequest walkSound{};
	walkSound.position = position;	//音源位置を登録
	walkSound.seLabel = seLabel;
	walkSound.source = source;		//発生源のゲームオブジェクトを指定
	Emit(walkSound);

	timer = interval;				//足音を鳴らした時は初期化してもどす
}

void SoundEventSystem::Emit(const SoundEmitRequest& soundEvent)
{
	// 鳴らすSEが指定されていない要求は、データベースの設定を引けないため捨てる。
	if (!soundEvent.seLabel)
	{
		return;
	}

	//seLabelに対応するデータベース設定を取得
	const SoundData& definition =
		SoundDataBase::GetInstance().GetDefinition(*soundEvent.seLabel);

	//引数を直接変更せず、データベース設定を適用した解決済みイベントを作成
	ResolvedSoundEvent resolvedEvent{};

	resolvedEvent.position = soundEvent.position;
	resolvedEvent.seLabel = soundEvent.seLabel;
	resolvedEvent.source = soundEvent.source;

	//基準音量はSoundManager側で適用するため、ここではイベント固有の倍率だけを保持する
	resolvedEvent.volumeMultiplier = std::clamp(
		soundEvent.volumeMultiplier,
		0.0f,
		1.0f);

	resolvedEvent.affectsGameplay = definition.affectsGameplay;

	resolvedEvent.maxDistance =
		definition.affectsGameplay
		? (std::max)(definition.maxDistance, 0.0f)
		: 0.0f;

	resolvedEvent.type = definition.eventType;

	mSoundEvents.emplace_back(resolvedEvent);

	//ゲームに影響しない(UI等の)音なら、NPCやデバッグ表示への通知は行わない
	if (!resolvedEvent.affectsGameplay)
	{
		return;
	}

	for (ISoundObserver* observer : mObservers)
	{
		if (observer)
		{
			observer->OnSoundEmitted(resolvedEvent);
		}
	}

}

/**
 * @brief 予約音を発音し、経過時間に応じてBGMのフェードを進める
 * @param deltaTime ゲーム内経過時間（秒）
 */
void SoundEventSystem::Update(float deltaTime)
{
	//todoここ重い
	Transform* listenerTransform = nullptr;

	if (Scene* scene = SceneManager::GetInstance().GetCurrentScene())
	{
		//タイトル画面にはプレイヤーがいないため、未検出でも警告せず通常の音量で再生する。
		if (GameObject* player = scene->FindGameObjectWithTag(Tag::Player))
		{
			listenerTransform = player->GetComponent<Transform>();
		}
	}

	for (const ResolvedSoundEvent& soundEvent : mSoundEvents)
	{
		if (soundEvent.seLabel)
		{
			float volumeMultiplier = std::clamp(soundEvent.volumeMultiplier, 0.0f, 1.0f);

			if (listenerTransform && soundEvent.affectsGameplay)
			{
				volumeMultiplier = CalculateAttenuatedVolume(soundEvent,listenerTransform->GetWorldPosition());
			}

			// 距離減衰後の音量をそのまま渡し、再生Voiceの生成や管理はSoundManagerに委ねる。
			SoundManager::GetInstance().PlaySE(
				*soundEvent.seLabel,
				volumeMultiplier,
				soundEvent.source);
		}
	}
	mSoundVisualizer.Update(deltaTime);
	SoundManager::GetInstance().Update(deltaTime);

	
	mSoundEvents.clear();
}


/** @brief 旧Sceneの発生元を含む予約音と表示だけを消し、永続Observerの登録は維持する */
void SoundEventSystem::Clear()
{
	mSoundEvents.clear();
	mSoundVisualizer.Clear();
}

//距離減衰を行うクラス。別のクラスにあとから映す
float SoundEventSystem::CalculateAttenuatedVolume(
	const ResolvedSoundEvent& soundEvent,
	const DirectX::SimpleMath::Vector3& listenerPosition) const
{
	const float volumeMultiplier = std::clamp(
		soundEvent.volumeMultiplier, 0.0f, 1.0f);

	// maxDistanceが0以下のイベントは距離減衰を使用しない。
	if (soundEvent.maxDistance <= 0.0f)
	{
		return volumeMultiplier;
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

	return volumeMultiplier * curvedAttenuation;
}


