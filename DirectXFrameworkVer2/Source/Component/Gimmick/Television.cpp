#include "Television.h"
#include "TelevisionScreenRenderer.h"
#include "GameObject.h"
#include "SceneManager.h"
#include "SoundManager.h"

Television::Television(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
	RegisterGameObjectProperty("ScreenObject", "Screen Object", mScreenObject);
	RegisterBoolProperty("IsPoweredOn", "Power On", mIsPoweredOn);
}

Television::~Television()
{
	if (mSoundStarted)
	{
		SoundManager::GetInstance().StopSE(SE_LABEL::TV, mOwner);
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

void Television::UpdateRuntime(float)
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
	if (!GetEnable())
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
	const bool shouldPlay = mIsPoweredOn && GetEnable() && mOwner->GetActive() &&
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
		sound.PlaySE(SE_LABEL::TV, 1.0f, mOwner);
	}
	else
	{
		sound.StopSE(SE_LABEL::TV, mOwner);
	}
}
