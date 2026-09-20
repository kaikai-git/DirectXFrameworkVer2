#pragma once
#include "XAudio2Backend.h"

class SoundManager
{
private:
	// 初回のSwitchBGMでも停止対象が未初期化にならないよう、既存ラベルで初期化する。
	BGM_LABEL playingBGMLabel = BGM_LABEL::TITLE;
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

	//データベースの基準音量へ、呼び出し側が指定した倍率を掛けてSEを再生する
	void PlaySE(SE_LABEL label, float volumeMultiplier = 1.0f);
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

