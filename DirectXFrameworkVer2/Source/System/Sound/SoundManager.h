#pragma once
#include "XAudio2Backend.h"

class SoundManager
{
private:
	BGM_LABEL playingBGMLabel;
	SoundManager();
	~SoundManager();
	XAudio2Backend sound;
public:
	SoundManager(const SoundManager&) = delete;
	SoundManager& operator = (const SoundManager&) = delete;

	void PlayBGM(BGM_LABEL label);
	void ResumeBGM(BGM_LABEL label);
	void StopBGM(BGM_LABEL label);

	void SwitchBGM(BGM_LABEL label);

	void PlaySE(SE_LABEL label, float volume = 1.0f);
	void ResumeSE(SE_LABEL label);
	void StopSE(SE_LABEL label);
	void Update();

	void SetMasterVolume(float volume);
	void SetBGMVolume(float volume);
	void SetSEVolume(float volume);


	static SoundManager& GetInstance()
	{
		static SoundManager instance;
		return instance;
	}
};

