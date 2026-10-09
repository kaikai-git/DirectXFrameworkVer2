#pragma once

#include <xaudio2.h>
#include <string>
#include "SoundTypes.h"
#include <vector>

class XAudio2Backend {
private:
	struct SEVoice
	{
		IXAudio2SourceVoice* voice = nullptr;
		const void* ownerKey = nullptr;
	};

	// パラメータ構造体
	typedef struct 
	{
		std::string assetKey;	// AssetRegistryへ登録された音声アセット名
		bool bLoop;			// trueでループ。通常BGMはture、SEはfalse。
	} PARAM;

	// enumの並びと同じ順序で登録し、ラベルから再生するアセットを一意に決める。
	PARAM m_bgmParam[(int)BGM_LABEL::MAX] =
	{
		{"BGM_Test", true},
		{"BGM_TitleA", true},
		{"BGM_TitleB", true},
		{"BGM_TitleC", true},
		{"BGM_Chace", true},
	};

	IXAudio2* m_pXAudio2 = NULL;
	bool mEnginePaused = false;
	IXAudio2MasteringVoice* m_pMasteringVoice = NULL;
	IXAudio2SubmixVoice* m_BGMSubmix = NULL;
	IXAudio2SubmixVoice* m_SESubmix = NULL;

	IXAudio2SourceVoice* m_bgmVoice[(int)BGM_LABEL::MAX] = {};
	std::vector<SEVoice> m_seVoices[static_cast<int>(SE_LABEL::MAX)];	//同じSEを同時に鳴らし、発生元ごとに停止できるようにする

	WAVEFORMATEXTENSIBLE m_bgmWfx[(int)BGM_LABEL::MAX];
	WAVEFORMATEXTENSIBLE m_seWfx[(int)SE_LABEL::MAX];

	XAUDIO2_BUFFER m_bgmBuffer[(int)BGM_LABEL::MAX];
	XAUDIO2_BUFFER m_seBuffer[(int)SE_LABEL::MAX];

	BYTE* m_bgmData[(int)BGM_LABEL::MAX] = {};
	bool mMediaFoundationInitialized = false;
	bool mCOMInitialized = false;
	BYTE* m_seData[(int)SE_LABEL::MAX] = {};

	HRESULT FindChunk(HANDLE, DWORD, DWORD&, DWORD&);
	HRESULT ReadChunkData(HANDLE, void*, DWORD, DWORD);
	void CleanupFinishedSEVoices(SE_LABEL label);

public:
	// ゲームループ開始前に呼び出すサウンドの初期化処理
	HRESULT Init(void);

	// ゲームループ終了後に呼び出すサウンドの解放処理
	void Uninit(void);
	void Update();
	/** @brief 再生カーソルとバッファを保持したまま、音声エンジン全体を一時停止する */
	void PauseAll();
	/**
	 * @brief 一時停止前の位置から音声エンジンを再開する
	 * @return 再開できた場合、または一時停止していない場合はtrue
	 */
	bool ResumeAll();
	/** @brief エンジンの一時停止状態を変えずに、全BGM・SEのVoiceを破棄する */
	void StopAll();

	void PlayBGM(BGM_LABEL label);
	void ResumeBGM(BGM_LABEL label);
	void StopBGM(BGM_LABEL label);

	void PlaySE(SE_LABEL label, float volume = 1.0f, const void* ownerKey = nullptr);
	void ResumeSE(SE_LABEL label);
	void StopSE(SE_LABEL label);
	/**
	 * @brief 指定した発生元のSEを停止し、ループ中のVoiceも破棄する
	 * @param label 停止するSEの種類
	 * @param ownerKey 再生元を識別するキー
	 */
	void StopSE(SE_LABEL label, const void* ownerKey);
	/**
	 * @brief 指定した発生元のSEが再生中か確認する
	 * @param label 確認するSEの種類
	 * @param ownerKey 再生元を識別するキー
	 * @return 対応する音声バッファが残っている場合はtrue
	 */
	bool IsSEPlaying(SE_LABEL label, const void* ownerKey) const;

	void SetMasterVolume(float volume);
	void SetBGMVolume(float volume);
	/**
	 * @brief 全体のBGM音量を保ったまま指定した曲だけの音量を変える
	 * @param label 対象のBGM
	 * @param volume SourceVoiceへ設定する音量
	 */
	void SetBGMVoiceVolume(BGM_LABEL label, float volume);
	void SetSEVolume(float volume);
};
