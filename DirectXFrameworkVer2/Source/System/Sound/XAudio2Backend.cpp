
#include "XAudio2Backend.h"
#include <algorithm>
#include "Asset/AssetRegistry.h"
#include "SoundDataBase.h"

#ifdef _XBOX //Big-Endian
#define fourccRIFF 'RIFF'
#define fourccDATA 'data'
#define fourccFMT 'fmt '
#define fourccWAVE 'WAVE'
#define fourccXWMA 'XWMA'
#define fourccDPDS 'dpds'
#endif
#ifndef _XBOX //Little-Endian
#define fourccRIFF 'FFIR'
#define fourccDATA 'atad'
#define fourccFMT ' tmf'
#define fourccWAVE 'EVAW'
#define fourccXWMA 'AMWX'
#define fourccDPDS 'sdpd'
#endif

//=============================================================================
// 初期化
//=============================================================================
HRESULT XAudio2Backend::Init()
{
	HRESULT hr;

	HANDLE hFile;
	DWORD  dwChunkSize;
	DWORD  dwChunkPosition;
	DWORD  filetype;

	// COMの初期化
	hr = CoInitializeEx(NULL, COINIT_MULTITHREADED);
	if (FAILED(hr)) {
		CoUninitialize();
		return -1;
	}

	/**** Create XAudio2 ****/
	hr = XAudio2Create(&m_pXAudio2, 0);		// 第二引数は､動作フラグ デバッグモードの指定(現在は未使用なので0にする)
	//hr=XAudio2Create(&g_pXAudio2, 0, XAUDIO2_DEFAULT_PROCESSOR);		// 第三引数は、windowsでは無視
	if (FAILED(hr)) {
		CoUninitialize();
		return -1;
	}

	/**** Create Mastering Voice ****/
	hr = m_pXAudio2->CreateMasteringVoice(&m_pMasteringVoice);			// 今回はＰＣのデフォルト設定に任せている
	/*, XAUDIO2_DEFAULT_CHANNELS, XAUDIO2_DEFAULT_SAMPLERATE, 0, 0, NULL*/		// 本当６個の引数を持っている
	if (FAILED(hr)) {
		if (m_pXAudio2)	m_pXAudio2->Release();
		CoUninitialize();
		return -1;
	}

	///**** Create SubMixBGM Voice ****/
	hr = m_pXAudio2->CreateSubmixVoice(
		&m_BGMSubmix,
		2,          // ステレオ
		44100       // サンプルレート（Waveと合わせる）
	);
	/*, XAUDIO2_DEFAULT_CHANNELS, XAUDIO2_DEFAULT_SAMPLERATE, 0, 0, NULL*/		// 本当６個の引数を持っている
	if (FAILED(hr)) {
		if (m_pXAudio2)	m_pXAudio2->Release();
		CoUninitialize();
		return -1;
	}

	///**** Create SubMixSE Voice ****/
	hr = m_pXAudio2->CreateSubmixVoice(
		&m_SESubmix,
		2,          // ステレオ
		44100       // サンプルレート（Waveと合わせる）
	);	/*, XAUDIO2_DEFAULT_CHANNELS, XAUDIO2_DEFAULT_SAMPLERATE, 0, 0, NULL*/		// 本当６個の引数を持っている
	if (FAILED(hr)) {
		if (m_pXAudio2)	m_pXAudio2->Release();
		CoUninitialize();
		return -1;
	}

	

	/**** InitalizeBGM Sound ****/
	for (int i = 0; i < (int)BGM_LABEL::MAX; i++)
	{
		memset(&m_bgmWfx[i], 0, sizeof(WAVEFORMATEXTENSIBLE));
		memset(&m_bgmBuffer[i], 0, sizeof(XAUDIO2_BUFFER));

		const std::string soundPath = AssetRegistry::GetInstance().GetSoundPath(m_bgmParam[i].assetKey);

		if (soundPath.empty())
		{
			return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
		}

		hFile = CreateFileA(soundPath.c_str(), GENERIC_READ, FILE_SHARE_READ, NULL,
			OPEN_EXISTING, 0, NULL);
		if (hFile == INVALID_HANDLE_VALUE) {
			return HRESULT_FROM_WIN32(GetLastError());
		}
		if (SetFilePointer(hFile, 0, NULL, FILE_BEGIN) == INVALID_SET_FILE_POINTER) {
			return HRESULT_FROM_WIN32(GetLastError());
		}

		//check the file type, should be fourccWAVE or 'XWMA'
		FindChunk(hFile, fourccRIFF, dwChunkSize, dwChunkPosition);
		ReadChunkData(hFile, &filetype, sizeof(DWORD), dwChunkPosition);
		if (filetype != fourccWAVE)		return S_FALSE;

		FindChunk(hFile, fourccFMT, dwChunkSize, dwChunkPosition);
		ReadChunkData(hFile, &m_bgmWfx[i], dwChunkSize, dwChunkPosition);

		//fill out the audio data buffer with the contents of the fourccDATA chunk
		FindChunk(hFile, fourccDATA, dwChunkSize, dwChunkPosition);
		m_bgmData[i] = new BYTE[dwChunkSize];
		ReadChunkData(hFile, m_bgmData[i], dwChunkSize, dwChunkPosition);

		CloseHandle(hFile);

		// 	サブミットボイスで利用するサブミットバッファの設定
		m_bgmBuffer[i].AudioBytes = dwChunkSize;
		m_bgmBuffer[i].pAudioData = m_bgmData[i];
		m_bgmBuffer[i].Flags = XAUDIO2_END_OF_STREAM;
		if (m_bgmParam[i].bLoop)
			m_bgmBuffer[i].LoopCount = XAUDIO2_LOOP_INFINITE;
		else
			m_bgmBuffer[i].LoopCount = 0;

		m_pXAudio2->CreateSourceVoice(&m_bgmVoice[i], &(m_bgmWfx[i].Format));
	}

	/**** Initialize SE Sound ****/
	for (int i = 0; i < (int)SE_LABEL::MAX; i++)
	{
		ZeroMemory(&m_seWfx[i], sizeof(WAVEFORMATEXTENSIBLE));
		ZeroMemory(&m_seBuffer[i], sizeof(XAUDIO2_BUFFER));

		const SoundDefinition& soundDefinition = SoundDataBase::GetInstance().GetDefinition(static_cast<SE_LABEL>(i));
		const std::string soundPath = AssetRegistry::GetInstance().GetSoundPath(soundDefinition.assetKey);

		if (soundPath.empty())
		{
			return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
		}

		hFile = CreateFileA(soundPath.c_str(), GENERIC_READ, FILE_SHARE_READ, NULL,
			OPEN_EXISTING, 0, NULL);
		if (hFile == INVALID_HANDLE_VALUE)
			return HRESULT_FROM_WIN32(GetLastError());

		FindChunk(hFile, fourccRIFF, dwChunkSize, dwChunkPosition);
		ReadChunkData(hFile, &filetype, sizeof(DWORD), dwChunkPosition);
		if (filetype != fourccWAVE) return S_FALSE;

		FindChunk(hFile, fourccFMT, dwChunkSize, dwChunkPosition);
		ReadChunkData(hFile, &m_seWfx[i], dwChunkSize, dwChunkPosition);

		FindChunk(hFile, fourccDATA, dwChunkSize, dwChunkPosition);
		m_seData[i] = new BYTE[dwChunkSize];
		ReadChunkData(hFile, m_seData[i], dwChunkSize, dwChunkPosition);

		CloseHandle(hFile);

		m_seBuffer[i].AudioBytes = dwChunkSize;
		m_seBuffer[i].pAudioData = m_seData[i];
		m_seBuffer[i].Flags = XAUDIO2_END_OF_STREAM;

		if (soundDefinition.loop)
		{
			m_seBuffer[i].LoopCount = XAUDIO2_LOOP_INFINITE;

		}
		else
		{
			m_seBuffer[i].LoopCount = 0;

		}
	}

	return hr;
}

//=============================================================================
// 開放処理
//=============================================================================
void XAudio2Backend::Uninit(void)
{
	//BGM
	for (int i = 0; i < (int)BGM_LABEL::MAX; i++)
	{
		if (m_bgmVoice[i])
		{
			m_bgmVoice[i]->Stop();
			m_bgmVoice[i]->FlushSourceBuffers();
			m_bgmVoice[i]->DestroyVoice();
			m_bgmVoice[i] = nullptr;
		}

		delete[] m_bgmData[i];
		m_bgmData[i] = nullptr;
	}

	//SE
	for (int i = 0; i < (int)SE_LABEL::MAX; i++)
	{
		for (IXAudio2SourceVoice* voice : m_seVoices[i])
		{
			if (!voice)
			{
				continue;
			}

			voice->Stop();
			voice->FlushSourceBuffers();
			voice->DestroyVoice();
		}
		m_seVoices[i].clear();

		delete[] m_seData[i];
		m_seData[i] = nullptr;
	}

	m_pMasteringVoice->DestroyVoice();

	if (m_pXAudio2) m_pXAudio2->Release();

	// COMの破棄
	CoUninitialize();
}

/**
 * @brief 再生を終了したSEのVoiceを毎フレーム整理する
 */
void XAudio2Backend::Update()
{
	for (int i = 0; i < static_cast<int>(SE_LABEL::MAX); ++i)
	{
		CleanupFinishedSEVoices(static_cast<SE_LABEL>(i));
	}
}

//BGM
//=============================================================================
// 再生
//=============================================================================
void XAudio2Backend::PlayBGM(BGM_LABEL label)
{
	IXAudio2SourceVoice*& pSV = m_bgmVoice[(int)label];

	// 既存ボイスがあれば破棄
	if (pSV)
	{
		pSV->Stop();
		pSV->FlushSourceBuffers();
		pSV->DestroyVoice();
		pSV = nullptr;
	}

	// Submix 接続設定
	XAUDIO2_SEND_DESCRIPTOR sendDesc = {};
	sendDesc.Flags = 0;
	sendDesc.pOutputVoice = m_BGMSubmix;

	XAUDIO2_VOICE_SENDS sendList = {};
	sendList.SendCount = 1;
	sendList.pSends = &sendDesc;

	// SourceVoice 作成（← ここが重要）
	HRESULT hr = m_pXAudio2->CreateSourceVoice(
		&pSV,
		&(m_bgmWfx[(int)label].Format),
		0,
		XAUDIO2_DEFAULT_FREQ_RATIO,
		nullptr,
		&sendList
	);

	if (FAILED(hr)) return;

	// バッファ投入
	pSV->SubmitSourceBuffer(&m_bgmBuffer[(int)label]);

	// 再生
	pSV->Start(0);

}
//=============================================================================
// 停止
//=============================================================================
void XAudio2Backend::StopBGM(BGM_LABEL label)
{
	if (m_bgmVoice[(int)label] == NULL) return;

	XAUDIO2_VOICE_STATE xa2state;
	m_bgmVoice[(int)label]->GetState(&xa2state);
	if (xa2state.BuffersQueued)
	{
		m_bgmVoice[(int)label]->Stop(0);
	}
}

//=============================================================================
// 一時停止
//=============================================================================
void XAudio2Backend::ResumeBGM(BGM_LABEL label)
{
	IXAudio2SourceVoice*& pSV = m_bgmVoice[(int)label];
	pSV->Start();
}

//BGM
//=============================================================================
// 再生
//=============================================================================
void XAudio2Backend::PlaySE(SE_LABEL label, float volume)
{
	const int labelIndex = static_cast<int>(label);
	if (labelIndex < 0 || labelIndex >= static_cast<int>(SE_LABEL::MAX))
	{
		return;
	}

	//再生が終了したVoiceだけを破棄し、再生中の同じSEは残す
	CleanupFinishedSEVoices(label);

	IXAudio2SourceVoice* sourceVoice = nullptr;

	// Submix 接続設定
	XAUDIO2_SEND_DESCRIPTOR sendDesc = {};
	sendDesc.Flags = 0;
	sendDesc.pOutputVoice = m_SESubmix;

	XAUDIO2_VOICE_SENDS sendList = {};
	sendList.SendCount = 1;
	sendList.pSends = &sendDesc;

	// SourceVoice 作成（← ここが重要）
	HRESULT hr = m_pXAudio2->CreateSourceVoice(
		&sourceVoice,
		&(m_seWfx[labelIndex].Format),
		0,
		XAUDIO2_DEFAULT_FREQ_RATIO,
		nullptr,
		&sendList
	);

	if (FAILED(hr)) return;

	// Submix全体ではなく、このSEだけに距離減衰後の音量を設定する。
	sourceVoice->SetVolume(std::clamp(volume, 0.0f, 1.0f));

	// バッファ投入
	hr = sourceVoice->SubmitSourceBuffer(&m_seBuffer[labelIndex]);
	if (FAILED(hr))
	{
		sourceVoice->DestroyVoice();
		return;
	}

	// 再生
	hr = sourceVoice->Start(0);
	if (FAILED(hr))
	{
		sourceVoice->DestroyVoice();
		return;
	}

	m_seVoices[labelIndex].emplace_back(sourceVoice);

}
//=============================================================================
// 停止
//=============================================================================
void XAudio2Backend::StopSE(SE_LABEL label)
{
	const int labelIndex = static_cast<int>(label);
	if (labelIndex < 0 || labelIndex >= static_cast<int>(SE_LABEL::MAX))
	{
		return;
	}

	for (IXAudio2SourceVoice* voice : m_seVoices[labelIndex])
	{
		if (voice)
		{
			voice->Stop(0);
		}
	}
}

//=============================================================================
// 一時停止
//=============================================================================
void XAudio2Backend::ResumeSE(SE_LABEL label)
{
	const int labelIndex = static_cast<int>(label);
	if (labelIndex < 0 || labelIndex >= static_cast<int>(SE_LABEL::MAX))
	{
		return;
	}

	for (IXAudio2SourceVoice* voice : m_seVoices[labelIndex])
	{
		if (voice)
		{
			voice->Start();
		}
	}
}

/**
 * @brief 再生が終了したSEのSourceVoiceを破棄する
 *
 * @param label 整理するSEの種類
 */
void XAudio2Backend::CleanupFinishedSEVoices(SE_LABEL label)
{
	auto& voices = m_seVoices[static_cast<int>(label)];

	std::erase_if(voices, [](IXAudio2SourceVoice* voice)
		{
			if (!voice)
			{
				return true;
			}

			XAUDIO2_VOICE_STATE state{};
			voice->GetState(&state);
			if (state.BuffersQueued != 0)
			{
				return false;
			}

			voice->DestroyVoice();
			return true;
		});
}


//=============================================================================
// 音量調整
//=============================================================================
void XAudio2Backend::SetMasterVolume(float volume)
{

	m_pMasteringVoice->SetVolume(volume);
}

void XAudio2Backend::SetBGMVolume(float volume)
{
	if (m_BGMSubmix)
	{
		m_BGMSubmix->SetVolume(volume);
	}
}

void XAudio2Backend::SetSEVolume(float volume)
{

	if (m_SESubmix)
	{
		m_SESubmix->SetVolume(volume);
	}
}


//=============================================================================
// ユーティリティ関数群
//=============================================================================
HRESULT XAudio2Backend::FindChunk(HANDLE hFile, DWORD fourcc, DWORD& dwChunkSize, DWORD& dwChunkDataPosition)
{
	HRESULT hr = S_OK;
	if (INVALID_SET_FILE_POINTER == SetFilePointer(hFile, 0, NULL, FILE_BEGIN))
		return HRESULT_FROM_WIN32(GetLastError());
	DWORD dwChunkType;
	DWORD dwChunkDataSize;
	DWORD dwRIFFDataSize = 0;
	DWORD dwFileType;
	DWORD bytesRead = 0;
	DWORD dwOffset = 0;
	while (hr == S_OK)
	{
		DWORD dwRead;
		if (0 == ReadFile(hFile, &dwChunkType, sizeof(DWORD), &dwRead, NULL))
			hr = HRESULT_FROM_WIN32(GetLastError());
		if (0 == ReadFile(hFile, &dwChunkDataSize, sizeof(DWORD), &dwRead, NULL))
			hr = HRESULT_FROM_WIN32(GetLastError());
		switch (dwChunkType)
		{
		case fourccRIFF:
			dwRIFFDataSize = dwChunkDataSize;
			dwChunkDataSize = 4;
			if (0 == ReadFile(hFile, &dwFileType, sizeof(DWORD), &dwRead, NULL))
				hr = HRESULT_FROM_WIN32(GetLastError());
			break;
		default:
			if (INVALID_SET_FILE_POINTER == SetFilePointer(hFile, dwChunkDataSize, NULL, FILE_CURRENT))
				return HRESULT_FROM_WIN32(GetLastError());
		}
		dwOffset += sizeof(DWORD) * 2;
		if (dwChunkType == fourcc)
		{
			dwChunkSize = dwChunkDataSize;
			dwChunkDataPosition = dwOffset;
			return S_OK;
		}
		dwOffset += dwChunkDataSize;
		if (bytesRead >= dwRIFFDataSize) return S_FALSE;
	}
	return S_OK;
}

HRESULT XAudio2Backend::ReadChunkData(HANDLE hFile, void* buffer, DWORD buffersize, DWORD bufferoffset)
{
	HRESULT hr = S_OK;
	if (INVALID_SET_FILE_POINTER == SetFilePointer(hFile, bufferoffset, NULL, FILE_BEGIN))
		return HRESULT_FROM_WIN32(GetLastError());
	DWORD dwRead;
	if (0 == ReadFile(hFile, buffer, buffersize, &dwRead, NULL))
		hr = HRESULT_FROM_WIN32(GetLastError());
	return hr;
}
