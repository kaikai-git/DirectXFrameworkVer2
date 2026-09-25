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

void SoundManager::PlayBGM(BGM_LABEL label)
{
	playingBGMLabel = label;	

	sound.PlayBGM(label);

}
void SoundManager::ResumeBGM(BGM_LABEL label)
{
	sound.ResumeBGM(label);

}
void SoundManager::StopBGM(BGM_LABEL label)
{
	sound.StopBGM(label);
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
}

void SoundManager::SwitchBGM(BGM_LABEL label)
{
	//BGMを止めて子更新する
	sound.StopBGM(playingBGMLabel);	
	sound.PlayBGM(label);			

	playingBGMLabel = label;		//更新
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

void SoundManager::Update()
{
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

