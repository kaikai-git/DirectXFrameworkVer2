#pragma once

#include <xaudio2.h>
#include <string>
#include "SoundTypes.h"
#include <vector>

class XAudio2Backend {
private:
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
	};

	IXAudio2* m_pXAudio2 = NULL;
	IXAudio2MasteringVoice* m_pMasteringVoice = NULL;
	IXAudio2SubmixVoice* m_BGMSubmix = NULL;
	IXAudio2SubmixVoice* m_SESubmix = NULL;

	IXAudio2SourceVoice* m_bgmVoice[(int)BGM_LABEL::MAX] = {};
	std::vector<IXAudio2SourceVoice*> m_seVoices[static_cast<int>(SE_LABEL::MAX)];	//同じSEを同時に鳴らせるように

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

	void PlayBGM(BGM_LABEL label);
	void ResumeBGM(BGM_LABEL label);
	void StopBGM(BGM_LABEL label);

	void PlaySE(SE_LABEL label, float volume = 1.0f);
	void ResumeSE(SE_LABEL label);
	void StopSE(SE_LABEL label);

	void SetMasterVolume(float volume);
	void SetBGMVolume(float volume);
	void SetSEVolume(float volume);
};
