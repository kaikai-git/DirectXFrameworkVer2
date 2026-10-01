#include "SoundManager.h"

#include "SoundDataBase.h"
#include <algorithm>

SoundManager::SoundManager()
{
	sound.Init();
}

SoundManager::~SoundManager()
{
	sound.Uninit();
}

void SoundManager::PlayBGM(BGM_LABEL label, float fadeInSeconds)
{
	playingBGMLabel = label;
	bgmFader.SetVolumeImmediately(label, 0.0f);
	sound.PlayBGM(label);
	bgmPlaying[static_cast<std::size_t>(label)] = true;
	bgmFader.StartFade(label, 1.0f, fadeInSeconds, false);
	sound.SetBGMVoiceVolume(label, bgmFader.GetVolume(label));
}
void SoundManager::ResumeBGM(BGM_LABEL label)
{
	sound.ResumeBGM(label);
	bgmPlaying[static_cast<std::size_t>(label)] = true;
	bgmFader.SetVolumeImmediately(label, 1.0f);
	sound.SetBGMVoiceVolume(label, 1.0f);
}
void SoundManager::StopBGM(BGM_LABEL label, float fadeOutSeconds)
{
	if (!bgmPlaying[static_cast<std::size_t>(label)])
	{
		return;
	}

	if (fadeOutSeconds <= 0.0f)
	{
		sound.StopBGM(label);
		bgmPlaying[static_cast<std::size_t>(label)] = false;
		bgmFader.SetVolumeImmediately(label, 0.0f);
		return;
	}

	bgmFader.StartFade(label, 0.0f, fadeOutSeconds, true);
}

/**
 * @brief ラベルごとに保持されるVoiceをすべて停止し、以前のシーンのBGMを残さない
 */
void SoundManager::StopAllBGM()
{
	for (int index = 0; index < static_cast<int>(BGM_LABEL::MAX); ++index)
	{
		sound.StopBGM(static_cast<BGM_LABEL>(index));
	}
	bgmPlaying.fill(false);
	bgmFader.Reset();
}

void SoundManager::StopAll()
{
	sound.StopAll();
	bgmPlaying.fill(false);
	bgmFader.Reset();
}

void SoundManager::SwitchBGM(BGM_LABEL label, float fadeSeconds)
{
	if (label == playingBGMLabel && bgmPlaying[static_cast<std::size_t>(label)])
	{
		if (bgmFader.IsStopping(label))
		{
			// 停止途中の再指定ではVoiceを作り直さず、現在の再生位置と音量から戻す。
			bgmFader.StartFade(label, 1.0f, fadeSeconds, false);
			sound.SetBGMVoiceVolume(label, bgmFader.GetVolume(label));
		}
		return;
	}

	// 連続した切り替えでも以前の曲が残らないよう、現在鳴っている曲をすべて対象にする。
	for (int index = 0; index < static_cast<int>(BGM_LABEL::MAX); ++index)
	{
		const BGM_LABEL currentLabel = static_cast<BGM_LABEL>(index);
		if (currentLabel != label && bgmPlaying[index])
		{
			StopBGM(currentLabel, fadeSeconds);
		}
	}

	if (bgmPlaying[static_cast<std::size_t>(label)] && bgmFader.IsStopping(label))
	{
		// クロスフェード中の曲へ戻る場合も再生位置を保ち、現在音量から増やす。
		playingBGMLabel = label;
		bgmFader.StartFade(label, 1.0f, fadeSeconds, false);
		sound.SetBGMVoiceVolume(label, bgmFader.GetVolume(label));
		return;
	}

	PlayBGM(label, fadeSeconds);
}

void SoundManager::FadeOutAllBGM(float seconds)
{
	for (int index = 0; index < static_cast<int>(BGM_LABEL::MAX); ++index)
	{
		if (bgmPlaying[index])
		{
			StopBGM(static_cast<BGM_LABEL>(index), seconds);
		}
	}
}

void SoundManager::PlaySE(SE_LABEL label, float volumeMultiplier, const GameObject* source)
{
	if (label == SE_LABEL::MAX)
	{
		return;
	}

	//すべての再生経路でデータベースの基準音量が反映されるよう、ここで一元的に計算する
	const SoundData& soundData = SoundDataBase::GetInstance().GetDefinition(label);
	const float playbackVolume = std::clamp(
		soundData.baseVolume * volumeMultiplier,
		0.0f,
		1.0f);

	sound.PlaySE(label, playbackVolume, source);
}
void SoundManager::ResumeSE(SE_LABEL label)
{
	sound.ResumeSE(label);

}

void SoundManager::StopSE(SE_LABEL label, const GameObject* source)
{
	if (source)
	{
		sound.StopSE(label, source);
		return;
	}

	sound.StopSE(label);

}

bool SoundManager::IsSEPlaying(SE_LABEL label, const GameObject* source) const
{
	return source && sound.IsSEPlaying(label, source);
}

void SoundManager::Update(float deltaTime)
{
	// Pause中はSoundEventSystemから呼ばれず音声エンジンも止まるため、再開後に同じ進捗から続ける。
	bgmFader.Update(deltaTime);
	for (int index = 0; index < static_cast<int>(BGM_LABEL::MAX); ++index)
	{
		if (!bgmPlaying[index])
		{
			continue;
		}

		const BGM_LABEL label = static_cast<BGM_LABEL>(index);
		sound.SetBGMVoiceVolume(label, bgmFader.GetVolume(label));
		if (bgmFader.ConsumeStopRequest(label))
		{
			sound.StopBGM(label);
			bgmPlaying[index] = false;
		}
	}
	sound.Update();
}

void SoundManager::SetMasterVolume(float volume)
{
	sound.SetMasterVolume(volume);
}
void SoundManager::SetBGMVolume(float volume)
{
	sound.SetBGMVolume(volume);
}
void SoundManager::SetSEVolume(float volume)
{
	sound.SetSEVolume(volume);
}

