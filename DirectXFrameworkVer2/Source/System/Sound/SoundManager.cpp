#include "SoundManager.h"

#include "SoundDataBase.h"
#include <algorithm>

SoundManager::SoundManager()
{
	mSound.Init();
}

SoundManager::~SoundManager()
{
	mSound.Uninit();
}

void SoundManager::PlayBGM(BGMLabel label, float fadeInSeconds)
{
	mPlayingBGMLabel = label;
	mBGMFader.SetVolumeImmediately(label, 0.0f);
	mSound.PlayBGM(label);
	mBGMPlaying[static_cast<std::size_t>(label)] = true;
	mBGMFader.StartFade(label, 1.0f, fadeInSeconds, false);
	mSound.SetBGMVoiceVolume(label, mBGMFader.GetVolume(label));
}
void SoundManager::ResumeBGM(BGMLabel label)
{
	mSound.ResumeBGM(label);
	mBGMPlaying[static_cast<std::size_t>(label)] = true;
	mBGMFader.SetVolumeImmediately(label, 1.0f);
	mSound.SetBGMVoiceVolume(label, 1.0f);
}
void SoundManager::StopBGM(BGMLabel label, float fadeOutSeconds)
{
	if (!mBGMPlaying[static_cast<std::size_t>(label)])
	{
		return;
	}

	if (fadeOutSeconds <= 0.0f)
	{
		mSound.StopBGM(label);
		mBGMPlaying[static_cast<std::size_t>(label)] = false;
		mBGMFader.SetVolumeImmediately(label, 0.0f);
		return;
	}

	mBGMFader.StartFade(label, 0.0f, fadeOutSeconds, true);
}

/**
 * @brief ラベルごとに保持されるVoiceをすべて停止し、以前のシーンのBGMを残さない
 */
void SoundManager::StopAllBGM()
{
	for (const BGMLabel label : EnumUtility::GetValues<BGMLabel>())
	{
		mSound.StopBGM(label);
	}
	mBGMPlaying.fill(false);
	mBGMFader.Reset();
}

void SoundManager::StopAll()
{
	mSound.StopAll();
	mBGMPlaying.fill(false);
	mBGMFader.Reset();
}

bool SoundManager::PauseGameAudio()
{
	return mSound.PauseGameAudio(mBGMPlaying);
}

void SoundManager::SwitchBGM(BGMLabel label, float fadeSeconds)
{
	if (label == mPlayingBGMLabel && mBGMPlaying[static_cast<std::size_t>(label)])
	{
		if (mBGMFader.IsStopping(label))
		{
			// 停止途中の再指定ではVoiceを作り直さず、現在の再生位置と音量から戻す。
			mBGMFader.StartFade(label, 1.0f, fadeSeconds, false);
			mSound.SetBGMVoiceVolume(label, mBGMFader.GetVolume(label));
		}
		return;
	}

	// 連続した切り替えでも以前の曲が残らないよう、現在鳴っている曲をすべて対象にする。
	for (const BGMLabel currentLabel : EnumUtility::GetValues<BGMLabel>())
	{
		if (currentLabel != label && mBGMPlaying[static_cast<std::size_t>(currentLabel)])
		{
			StopBGM(currentLabel, fadeSeconds);
		}
	}

	if (mBGMPlaying[static_cast<std::size_t>(label)] && mBGMFader.IsStopping(label))
	{
		// クロスフェード中の曲へ戻る場合も再生位置を保ち、現在音量から増やす。
		mPlayingBGMLabel = label;
		mBGMFader.StartFade(label, 1.0f, fadeSeconds, false);
		mSound.SetBGMVoiceVolume(label, mBGMFader.GetVolume(label));
		return;
	}

	PlayBGM(label, fadeSeconds);
}

void SoundManager::FadeOutAllBGM(float seconds)
{
	for (const BGMLabel label : EnumUtility::GetValues<BGMLabel>())
	{
		if (mBGMPlaying[static_cast<std::size_t>(label)])
		{
			StopBGM(label, seconds);
		}
	}
}

/** @brief 位置の有無にかかわらず基準音量は一度だけ掛ける */
void SoundManager::PlaySE(SELabel label, float volumeMultiplier, const GameObject* source,
	FootstepSurface surface, std::unique_ptr<SpatialSound> spatial)
{
	//すべての再生経路でデータベースの基準音量が反映されるよう、ここで一元的に計算する
	const SoundData& soundData = SoundDataBase::GetInstance().GetDefinition(label);
	const float playbackVolume = std::clamp(
		soundData.baseVolume * volumeMultiplier,
		0.0f,
		1.0f);

	mSound.PlaySE(label, playbackVolume, source, surface, std::move(spatial));
}

void SoundManager::ResumeSE(SELabel label)
{
	mSound.ResumeSE(label);

}

void SoundManager::StopSE(SELabel label, const GameObject* source)
{
	if (source)
	{
		mSound.StopSE(label, source);
		return;
	}

	mSound.StopSE(label);

}

bool SoundManager::IsSEPlaying(SELabel label, const GameObject* source) const
{
	return source && mSound.IsSEPlaying(label, source);
}

void SoundManager::Update(float deltaTime)
{
	// Pause中はSoundEventSystemから呼ばれず音声エンジンも止まるため、再開後に同じ進捗から続ける。
	mBGMFader.Update(deltaTime);
	for (const BGMLabel label : EnumUtility::GetValues<BGMLabel>())
	{
		const std::size_t index = static_cast<std::size_t>(label);
		if (!mBGMPlaying[index])
		{
			continue;
		}

		mSound.SetBGMVoiceVolume(label, mBGMFader.GetVolume(label));
		if (mBGMFader.ConsumeStopRequest(label))
		{
			mSound.StopBGM(label);
			mBGMPlaying[index] = false;
		}
	}
	mSound.Update(deltaTime);
}

void SoundManager::SetMasterVolume(float volume)
{
	mSound.SetMasterVolume(volume);
}
void SoundManager::SetBGMVolume(float volume)
{
	mSound.SetBGMVolume(volume);
}
void SoundManager::SetSEVolume(float volume)
{
	mSound.SetSEVolume(volume);
}

