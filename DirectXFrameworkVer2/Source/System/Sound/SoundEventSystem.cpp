#include "SoundEventSystem.h"
#include "SoundManager.h"
#include "Animation/FootstepSurfaceVolume.h"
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
	walkSound.isFootstep = true;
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
	resolvedEvent.isFootstep = soundEvent.isFootstep;
	if (soundEvent.source) resolvedEvent.sourceUUID = soundEvent.source->GetUUID();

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
	Scene* scene = SceneManager::GetInstance().GetCurrentScene();
	GameObject* player = scene ? scene->FindGameObjectWithTag(Tag::Player) : nullptr;
	for (const auto& event : mSoundEvents)
	{
		if (!event.seLabel) continue;
		FootstepSurface surface = FootstepSurface::Original;
		if (event.isFootstep) surface = FootstepSurfaceVolume::At(event.position);

		// 自分の足音は中央で鳴らす。足音は接地位置に残し、引きずる音だけは移動する敵へ追従する。
		std::unique_ptr<SpatialSound> spatial;
		const auto label = *event.seLabel;
		const bool drag = label >= SELabel::EnemyWeaponDrag01 && label <= SELabel::EnemyWeaponDrag07;
		if (player && event.source != player && (event.affectsGameplay || label == SELabel::LightSwitch))
		{
			const float range = event.affectsGameplay ? event.maxDistance :
				SoundDataBase::GetInstance().GetDefinition(label).maxDistance;
			spatial = std::make_unique<SpatialSound>(event.position, event.sourceUUID, range, drag);
		}
		SoundManager::GetInstance().PlaySE(label, event.volumeMultiplier, event.source, surface, std::move(spatial));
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
