#pragma once
#include "XAudio2Backend.h"

class GameObject;

class SoundManager
{
private:
	// 初回のSwitchBGMでも停止対象が未初期化にならないよう、既存ラベルで初期化する。
	BGM_LABEL playingBGMLabel = BGM_LABEL::ENVIROMENT;
	SoundManager();
	~SoundManager();
	XAudio2Backend sound;
public:
	SoundManager(const SoundManager&) = delete;
	SoundManager& operator = (const SoundManager&) = delete;

	void PlayBGM(BGM_LABEL label);
	void ResumeBGM(BGM_LABEL label);
	void StopBGM(BGM_LABEL label);
	/** @brief Play停止時などに、再生中の全BGMを停止する */
	void StopAllBGM();
	/** @brief 全BGM・SEの再生位置を保持して一時停止する */
	void PauseAll() { sound.PauseAll(); }
	/**
	 * @brief 一時停止した音声を続きから再開する
	 * @return 音声エンジンを再開できた場合はtrue
	 */
	bool ResumeAll() { return sound.ResumeAll(); }
	/** @brief Runtimeセッションで作られた全BGM・SEを破棄する */
	void StopAll() { sound.StopAll(); }

	void SwitchBGM(BGM_LABEL label);

	//データベースの基準音量へ、呼び出し側が指定した倍率を掛けてSEを再生する
	void PlaySE(SE_LABEL label, float volumeMultiplier = 1.0f, const GameObject* source = nullptr);
	void ResumeSE(SE_LABEL label);
	void StopSE(SE_LABEL label, const GameObject* source = nullptr);
	/**
	 * @brief 指定した発生元が再生中のSEを確認する
	 * @param label 確認するSEの種類
	 * @param source 再生元のゲームオブジェクト
	 * @return 指定した発生元のSEが再生中ならtrue
	 */
	bool IsSEPlaying(SE_LABEL label, const GameObject* source) const;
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

