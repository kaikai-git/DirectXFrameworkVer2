#include "Transform.h"
#include "Television.h"
#include "TelevisionScreenRenderer.h"
#include "GameObject.h"
#include "SceneManager.h"
#include "SoundManager.h"

Television::Television(GameObject* owner, int updateOrder)
	: Component(owner, updateOrder)
{
	RegisterGameObjectProperty("ScreenObject", "画面オブジェクト", mScreenObject);
	RegisterBoolProperty("IsPoweredOn", "電源オン", mIsPoweredOn);
}

Television::~Television()
{
	if (mSoundStarted)
	{
		SoundManager::GetInstance().StopSE(SELabel::TV, mOwner);
	}
}

void Television::StartRuntime()
{
	SyncScreen();
	SyncSound();
}

void Television::StartEditor()
{
	SyncScreen();
}

void Television::UpdateRuntime()
{
	SyncScreen();
	SyncSound();
}

void Television::UpdateEditor(float)
{
	SyncScreen();
	SyncSound();
}

void Television::OnInteracted()
{
	if (!IsEnabled())
	{
		return;
	}
	SetPoweredOn(!mIsPoweredOn);
}

void Television::SetPoweredOn(bool poweredOn)
{
	mIsPoweredOn = poweredOn;
	SyncScreen();
	SyncSound();
}

void Television::SyncScreen()
{
	if (GameObject* screen = mScreenObject.Get())
	{
		if (auto* renderer = screen->GetComponent<TelevisionScreenRenderer>())
		{
			renderer->SetPoweredOn(mIsPoweredOn);
		}
	}
}

void Television::SyncSound()
{
	const bool shouldPlay = mIsPoweredOn && IsEnabled() && mOwner->IsActive() &&
		SceneManager::GetInstance().IsRuntimeSession();
	if (shouldPlay == mSoundStarted)
	{
		return;
	}

	// 更新のたびにPlaySEを呼ぶと、ループVoiceが重なって消灯時にも音が残る。
	mSoundStarted = shouldPlay;
	SoundManager& sound = SoundManager::GetInstance();
	if (shouldPlay)
	{
		// テレビは敵への通知を行わず、点灯中は視点に追従して聞こえる向きを更新する。
		std::unique_ptr<SpatialSound> spatial;
		if (mTransform && SpatialSound::Listener().player)
		{
			// テレビの原点は底面にあるため、テレビ台の上にある画面中央付近から鳴らす。
			constexpr float speakerHeight = 5.0f;
			spatial = std::make_unique<SpatialSound>(mTransform->GetWorldPosition(), mOwner->GetUUID(), 150.0f, true, speakerHeight);
		}
		sound.PlaySE(SELabel::TV, 1.0f, mOwner, FootstepSurface::Original, std::move(spatial));
	}
	else
	{
		sound.StopSE(SELabel::TV, mOwner);
	}
}
