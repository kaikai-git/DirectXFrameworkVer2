
#include "XAudio2Backend.h"
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <mfapi.h>
#include <mferror.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <wrl/client.h>
#include <cstring>
#include <memory>
#include <new>
#include <string>
#include <vector>
#include "Asset/AssetRegistry.h"
#include "SoundDataBase.h"

#pragma comment(lib, "mfplat.lib")
#pragma comment(lib, "mfreadwrite.lib")
#pragma comment(lib, "mfuuid.lib")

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

namespace
{
	using Microsoft::WRL::ComPtr;

	/**
	 * @brief Media FoundationでMP3をPCMデータへデコードする
	 * @param filePath MP3ファイルのパス
	 * @param outFormat デコード後のPCM形式
	 * @param outData XAudio2へ渡す音声データ
	 * @param outDataSize 音声データのバイト数
	 * @return デコードに成功した場合はS_OK、それ以外は失敗したHRESULT
	 */
	HRESULT DecodeMp3ToPcm(
		const std::string& filePath,
		WAVEFORMATEXTENSIBLE& outFormat,
		BYTE*& outData,
		DWORD& outDataSize)
	{
		outData = nullptr;
		outDataSize = 0;

		const int widePathLength = MultiByteToWideChar(
			CP_ACP,
			0,
			filePath.c_str(),
			-1,
			nullptr,
			0);
		if (widePathLength <= 0)
		{
			return HRESULT_FROM_WIN32(GetLastError());
		}

		std::wstring widePath(static_cast<size_t>(widePathLength), L'\0');
		if (MultiByteToWideChar(
			CP_ACP,
			0,
			filePath.c_str(),
			-1,
			widePath.data(),
			widePathLength) == 0)
		{
			return HRESULT_FROM_WIN32(GetLastError());
		}

		ComPtr<IMFSourceReader> sourceReader;
		HRESULT hr = MFCreateSourceReaderFromURL(
			widePath.c_str(),
			nullptr,
			sourceReader.GetAddressOf());
		if (FAILED(hr))
		{
			return hr;
		}

		ComPtr<IMFMediaType> outputMediaType;
		hr = MFCreateMediaType(outputMediaType.GetAddressOf());
		if (FAILED(hr))
		{
			return hr;
		}

		hr = outputMediaType->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);
		if (SUCCEEDED(hr))
		{
			hr = outputMediaType->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_PCM);
		}
		if (SUCCEEDED(hr))
		{
			// PCM16はXAudio2で広く扱える形式なので、圧縮音声の差をここで吸収する。
			hr = outputMediaType->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 16);
		}
		if (FAILED(hr))
		{
			return hr;
		}

		hr = sourceReader->SetCurrentMediaType(
			MF_SOURCE_READER_FIRST_AUDIO_STREAM,
			nullptr,
			outputMediaType.Get());
		if (FAILED(hr))
		{
			return hr;
		}

		ComPtr<IMFMediaType> currentMediaType;
		hr = sourceReader->GetCurrentMediaType(
			MF_SOURCE_READER_FIRST_AUDIO_STREAM,
			currentMediaType.GetAddressOf());
		if (FAILED(hr))
		{
			return hr;
		}

		UINT32 channels = 0;
		UINT32 samplesPerSecond = 0;
		UINT32 bitsPerSample = 0;
		hr = currentMediaType->GetUINT32(MF_MT_AUDIO_NUM_CHANNELS, &channels);
		if (SUCCEEDED(hr))
		{
			hr = currentMediaType->GetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, &samplesPerSecond);
		}
		if (SUCCEEDED(hr))
		{
			hr = currentMediaType->GetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, &bitsPerSample);
		}
		if (FAILED(hr) || channels == 0 || samplesPerSecond == 0 || bitsPerSample != 16)
		{
			return FAILED(hr) ? hr : MF_E_INVALIDMEDIATYPE;
		}

		ZeroMemory(&outFormat, sizeof(outFormat));
		outFormat.Format.wFormatTag = WAVE_FORMAT_PCM;
		outFormat.Format.nChannels = static_cast<WORD>(channels);
		outFormat.Format.nSamplesPerSec = samplesPerSecond;
		outFormat.Format.wBitsPerSample = static_cast<WORD>(bitsPerSample);
		outFormat.Format.nBlockAlign = static_cast<WORD>(channels * bitsPerSample / 8);
		outFormat.Format.nAvgBytesPerSec =
			outFormat.Format.nSamplesPerSec * outFormat.Format.nBlockAlign;
		outFormat.Format.cbSize = 0;

		std::vector<BYTE> pcmData;
		for (;;)
		{
			DWORD actualStream = 0;
			DWORD streamFlags = 0;
			LONGLONG timestamp = 0;
			ComPtr<IMFSample> sample;
			hr = sourceReader->ReadSample(
				MF_SOURCE_READER_FIRST_AUDIO_STREAM,
				0,
				&actualStream,
				&streamFlags,
				&timestamp,
				sample.GetAddressOf());
			if (FAILED(hr))
			{
				return hr;
			}
			(void)actualStream;
			(void)timestamp;

			if ((streamFlags & MF_SOURCE_READERF_ERROR) != 0)
			{
				return E_FAIL;
			}
			if (!sample)
			{
				if ((streamFlags & MF_SOURCE_READERF_ENDOFSTREAM) != 0)
				{
					break;
				}

				continue;
			}

			ComPtr<IMFMediaBuffer> buffer;
			hr = sample->ConvertToContiguousBuffer(buffer.GetAddressOf());
			if (FAILED(hr))
			{
				return hr;
			}

			BYTE* lockedData = nullptr;
			DWORD maximumLength = 0;
			DWORD currentLength = 0;
			hr = buffer->Lock(&lockedData, &maximumLength, &currentLength);
			if (FAILED(hr))
			{
				return hr;
			}
			if (currentLength > maximumLength)
			{
				buffer->Unlock();
				return MF_E_INVALIDMEDIATYPE;
			}

			if (pcmData.size() + currentLength > MAXDWORD)
			{
				buffer->Unlock();
				return HRESULT_FROM_WIN32(ERROR_FILE_TOO_LARGE);
			}

			try
			{
				if (currentLength > 0)
				{
					pcmData.insert(pcmData.end(), lockedData, lockedData + currentLength);
				}
			}
			catch (...)
			{
				buffer->Unlock();
				return E_OUTOFMEMORY;
			}

			hr = buffer->Unlock();
			if (FAILED(hr))
			{
				return hr;
			}

			// 最終サンプルと終端フラグが同時に返る場合も、音声データを捨てずに取り込む。
			if ((streamFlags & MF_SOURCE_READERF_ENDOFSTREAM) != 0)
			{
				break;
			}
		}

		if (pcmData.empty() ||
			pcmData.size() % outFormat.Format.nBlockAlign != 0 ||
			pcmData.size() > MAXDWORD)
		{
			return MF_E_INVALIDMEDIATYPE;
		}

		outDataSize = static_cast<DWORD>(pcmData.size());
		outData = new (std::nothrow) BYTE[outDataSize];
		if (!outData)
		{
			outDataSize = 0;
			return E_OUTOFMEMORY;
		}

		std::memcpy(outData, pcmData.data(), outDataSize);
		return S_OK;
	}
}

/**
 * @brief WAVとMP3のBGM・SEを読み込み、XAudio2の再生環境を初期化する
 * @return 初期化に成功した場合はS_OK、それ以外は失敗したHRESULT
 */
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
		return hr;
	}
	mCOMInitialized = true;
	hr = MFStartup(MF_VERSION, MFSTARTUP_FULL);
	if (FAILED(hr))
	{
		return hr;
	}
	mMediaFoundationInitialized = true;

	/**** Create XAudio2 ****/
	hr = XAudio2Create(&m_pXAudio2, 0);		// 第二引数は､動作フラグ デバッグモードの指定(現在は未使用なので0にする)
	//hr=XAudio2Create(&g_pXAudio2, 0, XAUDIO2_DEFAULT_PROCESSOR);		// 第三引数は、windowsでは無視
	if (FAILED(hr)) {
		return hr;
	}

	/**** Create Mastering Voice ****/
	hr = m_pXAudio2->CreateMasteringVoice(&m_pMasteringVoice);			// 今回はＰＣのデフォルト設定に任せている
	/*, XAUDIO2_DEFAULT_CHANNELS, XAUDIO2_DEFAULT_SAMPLERATE, 0, 0, NULL*/		// 本当６個の引数を持っている
	if (FAILED(hr)) {
		if (m_pXAudio2)	m_pXAudio2->Release();
		m_pXAudio2 = nullptr;
		return hr;
	}

	///**** Create SubMixBGM Voice ****/
	hr = m_pXAudio2->CreateSubmixVoice(
		&m_BGMSubmix,
		2,          // ステレオ
		44100       // サンプルレート（Waveと合わせる）
	);
	/*, XAUDIO2_DEFAULT_CHANNELS, XAUDIO2_DEFAULT_SAMPLERATE, 0, 0, NULL*/		// 本当６個の引数を持っている
	if (FAILED(hr)) {
		return hr;
	}

	///**** Create SubMixSE Voice ****/
	hr = m_pXAudio2->CreateSubmixVoice(
		&m_SESubmix,
		2,          // ステレオ
		44100       // サンプルレート（Waveと合わせる）
	);	/*, XAUDIO2_DEFAULT_CHANNELS, XAUDIO2_DEFAULT_SAMPLERATE, 0, 0, NULL*/		// 本当６個の引数を持っている
	if (FAILED(hr)) {
		return hr;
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

		std::string extension = std::filesystem::path(soundPath).extension().string();
		std::transform(extension.begin(), extension.end(), extension.begin(), [](unsigned char value)
			{
				return static_cast<char>(std::tolower(value));
			});
		if (extension == ".mp3")
		{
			hr = DecodeMp3ToPcm(soundPath, m_bgmWfx[i], m_bgmData[i], dwChunkSize);
			if (FAILED(hr))
			{
				return hr;
			}
		}
		else if (extension == ".wav")
		{
			hFile = CreateFileA(soundPath.c_str(), GENERIC_READ, FILE_SHARE_READ, NULL,
				OPEN_EXISTING, 0, NULL);
			if (hFile == INVALID_HANDLE_VALUE)
			{
				return HRESULT_FROM_WIN32(GetLastError());
			}
			if (SetFilePointer(hFile, 0, NULL, FILE_BEGIN) == INVALID_SET_FILE_POINTER)
			{
				CloseHandle(hFile);
				return HRESULT_FROM_WIN32(GetLastError());
			}

			FindChunk(hFile, fourccRIFF, dwChunkSize, dwChunkPosition);
			ReadChunkData(hFile, &filetype, sizeof(DWORD), dwChunkPosition);
			if (filetype != fourccWAVE)
			{
				CloseHandle(hFile);
				return S_FALSE;
			}

			FindChunk(hFile, fourccFMT, dwChunkSize, dwChunkPosition);
			ReadChunkData(hFile, &m_bgmWfx[i], dwChunkSize, dwChunkPosition);

			FindChunk(hFile, fourccDATA, dwChunkSize, dwChunkPosition);
			m_bgmData[i] = new BYTE[dwChunkSize];
			ReadChunkData(hFile, m_bgmData[i], dwChunkSize, dwChunkPosition);
			CloseHandle(hFile);
		}
		else
		{
			return MF_E_UNSUPPORTED_BYTESTREAM_TYPE;
		}

		// WAVとMP3のデコード結果を同じSourceVoice入力へそろえる。
		m_bgmBuffer[i].AudioBytes = dwChunkSize;
		m_bgmBuffer[i].pAudioData = m_bgmData[i];
		m_bgmBuffer[i].Flags = XAUDIO2_END_OF_STREAM;
		if (m_bgmParam[i].bLoop)
			m_bgmBuffer[i].LoopCount = XAUDIO2_LOOP_INFINITE;
		else
			m_bgmBuffer[i].LoopCount = 0;

		hr = m_pXAudio2->CreateSourceVoice(&m_bgmVoice[i], &(m_bgmWfx[i].Format));
		if (FAILED(hr))
		{
			return hr;
		}
	}

	/**** Initialize SE Sound ****/
	for (int i = 0; i < (int)SE_LABEL::MAX; i++)
	{
		ZeroMemory(&m_seWfx[i], sizeof(WAVEFORMATEXTENSIBLE));
		ZeroMemory(&m_seBuffer[i], sizeof(XAUDIO2_BUFFER));

		const SoundData& soundDefinition = SoundDataBase::GetInstance().GetDefinition(static_cast<SE_LABEL>(i));
		const std::string soundPath = AssetRegistry::GetInstance().GetSoundPath(soundDefinition.assetKey);

		if (soundPath.empty())
		{
			return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
		}

		std::string extension = std::filesystem::path(soundPath).extension().string();
		std::transform(extension.begin(), extension.end(), extension.begin(), [](unsigned char value)
			{
				return static_cast<char>(std::tolower(value));
			});
		if (extension == ".mp3")
		{
			hr = DecodeMp3ToPcm(soundPath, m_seWfx[i], m_seData[i], dwChunkSize);
			if (FAILED(hr))
			{
				return hr;
			}
		}
		else if (extension == ".wav")
		{
			hFile = CreateFileA(soundPath.c_str(), GENERIC_READ, FILE_SHARE_READ, NULL,
				OPEN_EXISTING, 0, NULL);
			if (hFile == INVALID_HANDLE_VALUE)
			{
				return HRESULT_FROM_WIN32(GetLastError());
			}

			FindChunk(hFile, fourccRIFF, dwChunkSize, dwChunkPosition);
			ReadChunkData(hFile, &filetype, sizeof(DWORD), dwChunkPosition);
			if (filetype != fourccWAVE)
			{
				CloseHandle(hFile);
				return S_FALSE;
			}

			FindChunk(hFile, fourccFMT, dwChunkSize, dwChunkPosition);
			ReadChunkData(hFile, &m_seWfx[i], dwChunkSize, dwChunkPosition);

			FindChunk(hFile, fourccDATA, dwChunkSize, dwChunkPosition);
			m_seData[i] = new BYTE[dwChunkSize];
			ReadChunkData(hFile, m_seData[i], dwChunkSize, dwChunkPosition);
			CloseHandle(hFile);
		}
		else
		{
			return MF_E_UNSUPPORTED_BYTESTREAM_TYPE;
		}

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

/**
 * @brief XAudio2のVoice、音声データ、Media FoundationとCOMの利用状態を解放する
 */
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
		for (const SEVoice& playback : m_seVoices[i])
		{
			IXAudio2SourceVoice* voice = playback.voice;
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

	if (m_BGMSubmix)
	{
		m_BGMSubmix->DestroyVoice();
		m_BGMSubmix = nullptr;
	}
	if (m_SESubmix)
	{
		m_SESubmix->DestroyVoice();
		m_SESubmix = nullptr;
	}
	if (m_pMasteringVoice)
	{
		m_pMasteringVoice->DestroyVoice();
		m_pMasteringVoice = nullptr;
	}
	if (m_pXAudio2)
	{
		m_pXAudio2->Release();
		m_pXAudio2 = nullptr;
	}

	if (mMediaFoundationInitialized)
	{
		MFShutdown();
		mMediaFoundationInitialized = false;
	}

	// COMの破棄
	if (mCOMInitialized)
	{
		CoUninitialize();
		mCOMInitialized = false;
	}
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

/** @brief Voiceを停止・再作成せず、全BGM・SEの再生位置を保持して出力を止める */
void XAudio2Backend::PauseAll()
{
	if (!m_pXAudio2 || mEnginePaused) return;
	// エンジン停止なら個別Voiceの停止状態も保持され、Resume時に停止済みの音を誤って再生しない。
	m_pXAudio2->StopEngine();
	mEnginePaused = true;
}

/**
 * @brief 保持していたバッファとカーソルから全体の再生を再開する
 * @return エンジンの再開に成功した場合、または再開が不要な場合はtrue
 */
bool XAudio2Backend::ResumeAll()
{
	if (!m_pXAudio2 || !mEnginePaused) return true;
	// 再開失敗時はPauseを維持し、無音のままゲーム時間だけが進むことを防ぐ。
	if (FAILED(m_pXAudio2->StartEngine())) return false;
	mEnginePaused = false;
	return true;
}

/** @brief Runtimeで作られた音声と発生元参照を捨て、Editや次回Playへ持ち越さない */
void XAudio2Backend::StopAll()
{
	// 単なるStopではResume可能なバッファが残るため、セッション終了時はVoice自体を破棄する。
	for (auto& voice : m_bgmVoice)
	{
		if (!voice) continue;
		voice->DestroyVoice();
		voice = nullptr;
	}
	for (auto& voices : m_seVoices)
	{
		for (auto& playback : voices)
		{
			if (playback.voice) playback.voice->DestroyVoice();
		}
		voices.clear();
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
	if (pSV) pSV->Start();
}

//BGM
//=============================================================================
// 再生
//=============================================================================
void XAudio2Backend::PlaySE(SE_LABEL label, float volume, const void* ownerKey)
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

	m_seVoices[labelIndex].push_back({ sourceVoice, ownerKey });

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

	for (const SEVoice& playback : m_seVoices[labelIndex])
	{
		IXAudio2SourceVoice* voice = playback.voice;
		if (voice)
		{
			voice->Stop(0);
		}
	}
}

void XAudio2Backend::StopSE(SE_LABEL label, const void* ownerKey)
{
	const int labelIndex = static_cast<int>(label);
	if (labelIndex < 0 || labelIndex >= static_cast<int>(SE_LABEL::MAX))
	{
		return;
	}

	// 無限ループ中の現在のバッファはFlush後も残り得るため、対象Voice自体を破棄して確実に止める。
	std::erase_if(m_seVoices[labelIndex], [ownerKey](const SEVoice& playback)
		{
			if (playback.ownerKey != ownerKey)
			{
				return false;
			}
			if (playback.voice)
			{
				playback.voice->Stop(0);
				playback.voice->DestroyVoice();
			}
			return true;
		});
}

bool XAudio2Backend::IsSEPlaying(SE_LABEL label, const void* ownerKey) const
{
	const int labelIndex = static_cast<int>(label);
	if (labelIndex < 0 || labelIndex >= static_cast<int>(SE_LABEL::MAX))
	{
		return false;
	}

	for (const SEVoice& playback : m_seVoices[labelIndex])
	{
		if (!playback.voice || playback.ownerKey != ownerKey)
		{
			continue;
		}

		XAUDIO2_VOICE_STATE state{};
		playback.voice->GetState(&state);
		if (state.BuffersQueued != 0)
		{
			return true;
		}
	}

	return false;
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

	for (const SEVoice& playback : m_seVoices[labelIndex])
	{
		IXAudio2SourceVoice* voice = playback.voice;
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

	std::erase_if(voices, [](const SEVoice& playback)
		{
			IXAudio2SourceVoice* voice = playback.voice;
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

void XAudio2Backend::SetBGMVoiceVolume(BGM_LABEL label, float volume)
{
	IXAudio2SourceVoice* voice = m_bgmVoice[static_cast<int>(label)];
	if (voice)
	{
		voice->SetVolume(volume);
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
