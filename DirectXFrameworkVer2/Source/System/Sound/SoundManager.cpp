#include "SoundManager.h"

SoundManager::SoundManager()
{


	sound.Init();
}

SoundManager::~SoundManager()
{
	sound.Uninit();
}


//void SoundManage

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

void SoundManager::SwitchBGM(BGM_LABEL label)
{
	//BGMを止めて子更新する
	sound.StopBGM(playingBGMLabel);	
	sound.PlayBGM(label);			

	playingBGMLabel = label;		//更新
}

void SoundManager::PlaySE(SE_LABEL label, float volume)
{
	sound.PlaySE(label, volume);
}
void SoundManager::ResumeSE(SE_LABEL label)
{
	sound.ResumeSE(label);

}

void SoundManager::StopSE(SE_LABEL label)
{
	sound.StopSE(label);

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

