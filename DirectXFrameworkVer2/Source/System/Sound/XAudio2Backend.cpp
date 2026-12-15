
#define XAUDIO2_HELPER_FUNCTIONS
#include "XAudio2Backend.h"
#include <cmath>
#pragma comment(lib, "xaudio2.lib")
#include <algorithm>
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
	 * @brief Media Foundationで音声ファイルを16bitのPCMデータへデコードする
	 *
	 * MP3のほか、XAudio2がそのままでは受け付けない24bitなどのWAVも同じ形式へそろえるために使う。
	 * @param filePath 音声ファイルのパス
	 * @param outFormat デコード後のPCM形式
	 * @param outData XAudio2へ渡す音声データ
	 * @param outDataSize 音声データのバイト数
	 * @return デコードに成功した場合はS_OK、それ以外は失敗したHRESULT
	 */
	HRESULT DecodeToPCM16(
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
	hr = XAudio2Create(&mXAudio2, 0);		// 第二引数は､動作フラグ デバッグモードの指定(現在は未使用なので0にする)
	//hr=XAudio2Create(&g_pXAudio2, 0, XAUDIO2_DEFAULT_PROCESSOR);		// 第三引数は、windowsでは無視
	if (FAILED(hr)) {
		return hr;
	}

	/**** Create Mastering Voice ****/
	hr = mXAudio2->CreateMasteringVoice(&mMasteringVoice);			// 今回はＰＣのデフォルト設定に任せている
	/*, XAUDIO2_DEFAULT_CHANNELS, XAUDIO2_DEFAULT_SAMPLERATE, 0, 0, NULL*/		// 本当６個の引数を持っている
	if (FAILED(hr)) {
		if (mXAudio2)	mXAudio2->Release();
		mXAudio2 = nullptr;
		return hr;
	}

	///**** Create SubMixBGM Voice ****/
	hr = mXAudio2->CreateSubmixVoice(
		&mBGMSubmix,
		2,          // ステレオ
		44100       // サンプルレート（Waveと合わせる）
	);
	/*, XAUDIO2_DEFAULT_CHANNELS, XAUDIO2_DEFAULT_SAMPLERATE, 0, 0, NULL*/		// 本当６個の引数を持っている
	if (FAILED(hr)) {
		return hr;
	}

	// 出力先は物理スピーカーではなく既存のステレオSEバス。回折音も同じ音量設定を通す。
	hr = X3DAudioInitialize(SPEAKER_STEREO, X3DAUDIO_SPEED_OF_SOUND, mSpatialHandle);
	if (FAILED(hr)) return hr;
	hr = mXAudio2->CreateSubmixVoice(&mSESubmix, 2, 44100, 0, 1);
	if (FAILED(hr)) return hr;
	XAUDIO2_SEND_DESCRIPTOR output{ 0, mSESubmix };
	XAUDIO2_VOICE_SENDS sends{ 1, &output };
	hr = mXAudio2->CreateSubmixVoice(&mBendSubmix, 2, 44100, 0, 0, &sends);
	if (FAILED(hr)) return hr;

	/**** Initialize BGM Sound ****/
	for (int i = 0; i < static_cast<int>(EnumUtility::GetCount<BGMLabel>()); i++)
	{
		hr = LoadSoundAsset(mBGMParam[i].assetKey, mBGMParam[i].loop, mBGMWfx[i], mBGMData[i], mBGMBuffer[i]);
		// WAVEではないRIFFファイルで返るS_FALSEも、再生できないので初期化を打ち切る。
		if (hr != S_OK)
		{
			return hr;
		}

		hr = mXAudio2->CreateSourceVoice(&mBGMVoice[i], &(mBGMWfx[i].Format));
		if (FAILED(hr))
		{
			return hr;
		}
	}

	/**** Initialize SE Sound ****/
	for (const SELabel label : EnumUtility::GetValues<SELabel>())
	{
		const std::size_t i = static_cast<std::size_t>(label);
		const SoundData& soundDefinition = SoundDataBase::GetInstance().GetDefinition(label);

		hr = LoadSoundAsset(soundDefinition.assetKey, soundDefinition.loop, mSEWfx[i], mSEData[i], mSEBuffer[i]);
		if (hr != S_OK)
		{
			return hr;
		}
	}

	return hr;
}

/**
 * @brief 音声アセットをPCMデータとして読み込み、SourceVoiceへ渡すバッファを設定する
 * @param assetKey AssetRegistryへ登録された音声アセット名
 * @param loop 無限ループ再生にする場合はtrue
 * @param outFormat 音声データの形式の出力先
 * @param outData 読み込んだ音声データの出力先。解放はUninitで行う
 * @param outBuffer 再生に使うバッファの出力先
 * @return 読み込みに成功した場合はS_OK、WAVE以外のRIFFファイルならS_FALSE、それ以外は失敗したHRESULT
 */
HRESULT XAudio2Backend::LoadSoundAsset(
	const std::string& assetKey,
	bool loop,
	WAVEFORMATEXTENSIBLE& outFormat,
	BYTE*& outData,
	XAUDIO2_BUFFER& outBuffer)
{
	ZeroMemory(&outFormat, sizeof(WAVEFORMATEXTENSIBLE));
	ZeroMemory(&outBuffer, sizeof(XAUDIO2_BUFFER));

	const std::string soundPath = AssetRegistry::GetInstance().GetSoundPath(assetKey);

	if (soundPath.empty())
	{
		return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
	}

	DWORD dwChunkSize = 0;
	const std::string extension = AssetRegistry::GetLowerCaseExtension(soundPath);
	if (extension == ".mp3")
	{
		const HRESULT hr = DecodeToPCM16(soundPath, outFormat, outData, dwChunkSize);
		if (FAILED(hr))
		{
			return hr;
		}
	}
	else if (extension == ".wav")
	{
		HANDLE hFile = CreateFileA(soundPath.c_str(), GENERIC_READ, FILE_SHARE_READ, NULL,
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

		DWORD dwChunkPosition = 0;
		DWORD filetype = 0;
		FindChunk(hFile, fourccRIFF, dwChunkSize, dwChunkPosition);
		ReadChunkData(hFile, &filetype, sizeof(DWORD), dwChunkPosition);
		if (filetype != fourccWAVE)
		{
			CloseHandle(hFile);
			return S_FALSE;
		}

		FindChunk(hFile, fourccFMT, dwChunkSize, dwChunkPosition);
		ReadChunkData(hFile, &outFormat, dwChunkSize, dwChunkPosition);

		// fmtチャンクがPCMのタグのまま8bit・16bit以外を示すWAVは、XAudio2がVoiceを作れず音が鳴らない。
		// 24bitのような高音質の素材も鳴らせるよう、MP3と同じくMedia Foundationで16bitへ変換して読み込む。
		const WORD bitsPerSample = outFormat.Format.wBitsPerSample;
		if (outFormat.Format.wFormatTag == WAVE_FORMAT_PCM && bitsPerSample != 8 && bitsPerSample != 16)
		{
			CloseHandle(hFile);
			const HRESULT hr = DecodeToPCM16(soundPath, outFormat, outData, dwChunkSize);
			if (FAILED(hr))
			{
				return hr;
			}
		}
		else
		{
			FindChunk(hFile, fourccDATA, dwChunkSize, dwChunkPosition);
			outData = new BYTE[dwChunkSize];
			ReadChunkData(hFile, outData, dwChunkSize, dwChunkPosition);
			CloseHandle(hFile);
		}
	}
	else
	{
		return MF_E_UNSUPPORTED_BYTESTREAM_TYPE;
	}

	// WAVとMP3のデコード結果を同じSourceVoice入力へそろえる。
	outBuffer.AudioBytes = dwChunkSize;
	outBuffer.pAudioData = outData;
	outBuffer.Flags = XAUDIO2_END_OF_STREAM;
	outBuffer.LoopCount = loop ? XAUDIO2_LOOP_INFINITE : 0;

	return S_OK;
}

/**
 * @brief 出力先をSubmixへ接続したSourceVoiceを作成する
 * @param outVoice 作成したSourceVoiceの出力先
 * @param format 再生する音声データの形式
 * @param submix 接続先のSubmix。BGMとSEの音量を種類ごとにまとめて制御するために使う
 * @return 作成結果
 */
HRESULT XAudio2Backend::CreateSubmixedSourceVoice(
	IXAudio2SourceVoice** outVoice,
	const WAVEFORMATEX& format,
	IXAudio2SubmixVoice* submix)
{
	// Submix 接続設定
	XAUDIO2_SEND_DESCRIPTOR sendDesc = {};
	sendDesc.Flags = 0;
	sendDesc.pOutputVoice = submix;

	XAUDIO2_VOICE_SENDS sendList = {};
	sendList.SendCount = 1;
	sendList.pSends = &sendDesc;

	// SourceVoice 作成（← ここが重要）
	return mXAudio2->CreateSourceVoice(
		outVoice,
		&format,
		0,
		XAUDIO2_DEFAULT_FREQ_RATIO,
		nullptr,
		&sendList
	);
}

/**
 * @brief XAudio2のVoice、音声データ、Media FoundationとCOMの利用状態を解放する
 */
void XAudio2Backend::Uninit(void)
{
	// バッファを参照するVoiceを先に破棄し、音声データの解放後に再生されないようにする。
	StopAll();
	for (auto& data : mBGMData)
	{
		delete[] data;
		data = nullptr;
	}
	for (auto& data : mSEData)
	{
		delete[] data;
		data = nullptr;
	}

	if (mBGMSubmix)
	{
		mBGMSubmix->DestroyVoice();
		mBGMSubmix = nullptr;
	}
	mFootsteps.clear();
	if (mBendSubmix)
	{
		mBendSubmix->DestroyVoice();
		mBendSubmix = nullptr;
	}
	if (mSESubmix)
	{
		mSESubmix->DestroyVoice();
		mSESubmix = nullptr;
	}
	if (mMasteringVoice)
	{
		mMasteringVoice->DestroyVoice();
		mMasteringVoice = nullptr;
	}
	if (mXAudio2)
	{
		mXAudio2->Release();
		mXAudio2 = nullptr;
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
void XAudio2Backend::Update(float deltaTime)
{
	SoundListener listener;
	bool hasListener = false;
	for (const SELabel label : EnumUtility::GetValues<SELabel>())
	{
		CleanupFinishedSEVoices(label);
		const auto index = static_cast<size_t>(label);
		for (auto& playback : mSEVoices[index])
		{
			if (!playback.spatial || !playback.isPlaying) continue;
			if (!hasListener)
			{
				listener = SpatialSound::Listener();
				hasListener = true;
			}
			playback.spatial->Update(listener, deltaTime);
			ApplySpatial(playback, listener, mSEWfx[index].Format.nChannels);
		}
	}
}

/** @brief Voiceを停止・再作成せず、全BGM・SEの再生位置を保持して出力を止める */
void XAudio2Backend::PauseAll()
{
	if (!mXAudio2 || mEnginePaused) return;
	// エンジン停止なら個別Voiceの停止状態も保持され、Resume時に停止済みの音を誤って再生しない。
	mXAudio2->StopEngine();
	mEnginePaused = true;
}

/**
 * @brief 保持していたバッファとカーソルから全体の再生を再開する
 * @return エンジンの再開に成功した場合、または再開が不要な場合はtrue
 */
bool XAudio2Backend::ResumeAll()
{
	if (!mXAudio2 || !mEnginePaused) return true;
	// 再開失敗時はPauseを維持し、無音のままゲーム時間だけが進むことを防ぐ。
	if (FAILED(mXAudio2->StartEngine())) return false;
	mEnginePaused = false;
	return true;
}

/** @brief 全Voiceと再開対象の一覧を破棄し、次のシーンやPlayへ音を持ち越さないようにする */
void XAudio2Backend::StopAll()
{
	mPausedVoices.clear();
	for (auto& voice : mBGMVoice)
	{
		if (voice) voice->DestroyVoice();
		voice = nullptr;
	}
	for (auto& voices : mSEVoices)
	{
		for (const auto& playback : voices)
		{
			if (playback.voice) playback.voice->DestroyVoice();
		}
		voices.clear();
	}
}

bool XAudio2Backend::PauseGameAudio(const std::array<bool, EnumUtility::GetCount<BGMLabel>()>& playingBGM)
{
	std::vector<IXAudio2SourceVoice*> targets;
	const auto collect = [this, &targets](IXAudio2SourceVoice* voice)
	{
		if (!voice) return;
		// 再開リストに登録済みの音を重複して止めない。
		if (std::find(mPausedVoices.begin(), mPausedVoices.end(), voice) != mPausedVoices.end()) return;

		// 再生を終え、整理待ちになっているVoiceは再開リストに登録しない。
		XAUDIO2_VOICE_STATE state{};
		voice->GetState(&state, XAUDIO2_VOICE_NOSAMPLESPLAYED);
		if (state.BuffersQueued != 0) targets.push_back(voice);
	};
	for (std::size_t index = 0; index < playingBGM.size(); ++index)
	{
		if (playingBGM[index]) collect(mBGMVoice[index]);
	}
	for (const auto& voices : mSEVoices)
	{
		for (const auto& playback : voices)
		{
			if (playback.isPlaying) collect(playback.voice);
		}
	}

	const auto previouslyPausedCount = mPausedVoices.size();
	mPausedVoices.reserve(previouslyPausedCount + targets.size());
	for (auto* voice : targets)
	{
		// Stopはバッファと再生位置を保持するので、同じVoiceをStartすれば続きから鳴る。
		if (FAILED(voice->Stop()))
		{
			// 今回止めた音だけを再開し、再開に失敗したVoiceは一覧に残す。
			const auto firstNewVoice = mPausedVoices.begin() + previouslyPausedCount;
			const auto remaining = std::remove_if(firstNewVoice, mPausedVoices.end(), [](IXAudio2SourceVoice* stoppedVoice)
			{
				return SUCCEEDED(stoppedVoice->Start());
			});
			mPausedVoices.erase(remaining, mPausedVoices.end());
			return false;
		}
		mPausedVoices.push_back(voice);
	}
	return true;
}

bool XAudio2Backend::ResumeGameAudio()
{
	for (auto voice = mPausedVoices.begin(); voice != mPausedVoices.end(); ++voice)
	{
		if (SUCCEEDED((*voice)->Start())) continue;

		// 途中で再開に失敗したら、それまでに鳴らした音を止め直す。止め直せなかった音は一覧から外す。
		const auto stillPaused = std::remove_if(mPausedVoices.begin(), voice, [](IXAudio2SourceVoice* resumedVoice)
		{
			return FAILED(resumedVoice->Stop());
		});
		mPausedVoices.erase(stillPaused, voice);
		return false;
	}
	mPausedVoices.clear();
	return true;
}

/**
 * @brief 再開リストから外してVoiceを破棄し、解除時に破棄済みのVoiceへ触れないようにする
 * @param voice 破棄するVoice
 */
void XAudio2Backend::ReleaseSourceVoice(IXAudio2SourceVoice* voice)
{
	if (!voice) return;
	std::erase(mPausedVoices, voice);
	voice->DestroyVoice();
}

/**
 * @brief 曲のVoiceを作成し、先頭から再生を開始する
 * @param label 再生する曲
 */
void XAudio2Backend::PlayBGM(BGMLabel label)
{
	const int labelIndex = static_cast<int>(label);
	auto& voice = mBGMVoice[labelIndex];

	// 同じ曲を先頭から鳴らすため、既存のVoiceとその再生位置を破棄する。
	ReleaseSourceVoice(voice);
	voice = nullptr;

	if (FAILED(CreateSubmixedSourceVoice(&voice, mBGMWfx[labelIndex].Format, mBGMSubmix))) return;
	if (FAILED(voice->SubmitSourceBuffer(&mBGMBuffer[labelIndex])) || FAILED(voice->Start()))
	{
		ReleaseSourceVoice(voice);
		voice = nullptr;
	}
}

/**
 * @brief 曲を通常停止し、ゲーム内ポーズの解除で再開されないようにする
 * @param label 停止する曲
 */
void XAudio2Backend::StopBGM(BGMLabel label)
{
	auto* voice = mBGMVoice[static_cast<int>(label)];
	if (!voice) return;

	// ポーズですでに止めている曲は、再開の対象から外すだけで通常停止にできる。
	if (std::erase(mPausedVoices, voice) == 0) voice->Stop();
}

/**
 * @brief 指定曲を個別に再開し、ゲーム内ポーズの再開対象から外す
 * @param label 再開する曲
 */
void XAudio2Backend::ResumeBGM(BGMLabel label)
{
	auto* voice = mBGMVoice[static_cast<int>(label)];
	if (voice && SUCCEEDED(voice->Start()))
	{
		std::erase(mPausedVoices, voice);
	}
}

/**
 * @details
 * - 音声形式と床材を確認する。
 * - 素材と床材の組み合わせで加工結果を共有し、読み出し先だけを差し替える。
 */
XAUDIO2_BUFFER XAudio2Backend::FootstepBuffer(SELabel label, FootstepSurface surface)
{
	const auto index = static_cast<size_t>(label);
	XAUDIO2_BUFFER buffer = mSEBuffer[index];
	const auto& format = mSEWfx[index].Format;
	if (surface == FootstepSurface::Original || format.wBitsPerSample != 16 ||
		!buffer.pAudioData || (format.wFormatTag != WAVE_FORMAT_PCM &&
		format.wFormatTag != WAVE_FORMAT_EXTENSIBLE)) return buffer;

	auto [entry, inserted] = mFootsteps.try_emplace(std::make_pair(label, surface));
	if (inserted)
	{
		std::span<const int16_t> samples(reinterpret_cast<const int16_t*>(buffer.pAudioData),
			buffer.AudioBytes / sizeof(int16_t));
		entry->second = MakeFootstepSamples(samples, format.nChannels, format.nSamplesPerSec, surface);
	}
	if (!entry->second.empty()) buffer.pAudioData = reinterpret_cast<const BYTE*>(entry->second.data());
	return buffer;
}

/**
 * @details
 * - 直接音と回折音について、耳からの方向に対応するステレオ係数を求める。
 * - 経路ごとの音量を掛け、出力先ごとに高域の減衰を適用する。
 */
void XAudio2Backend::ApplySpatial(SEVoice& playback, const SoundListener& listener, UINT32 channels)
{
	X3DAUDIO_LISTENER ears{};
	ears.Position = { listener.position.x, listener.position.y, listener.position.z };
	ears.OrientFront = { listener.front.x, listener.front.y, listener.front.z };
	ears.OrientTop = { listener.up.x, listener.up.y, listener.up.z };
	// 距離減衰は経路長で計算済み。仮想音源からの距離では再度減衰させない。
	X3DAUDIO_DISTANCE_CURVE_POINT points[] = { { 0, 1 }, { 1, 1 } };
	X3DAUDIO_DISTANCE_CURVE flat{ points, 2 };
	const auto route = [&](const SoundPath& path, IXAudio2SubmixVoice* output)
	{
		float matrix[4]{};
		if (path.gain > 0)
		{
			X3DAUDIO_EMITTER source{};
			source.Position = { path.origin.x, path.origin.y, path.origin.z };
			source.ChannelCount = 1;
			source.CurveDistanceScaler = 1.0f;
			source.pVolumeCurve = &flat;
			float pan[2]{};
			X3DAUDIO_DSP_SETTINGS settings{};
			settings.SrcChannelCount = 1;
			settings.DstChannelCount = 2;
			settings.pMatrixCoefficients = pan;
			X3DAudioCalculate(mSpatialHandle, &ears, &source, X3DAUDIO_CALCULATE_MATRIX, &settings);
			// ステレオ素材は両チャンネルを等分して一つの点音源にまとめる。
			for (UINT32 i = 0; i < channels; ++i)
			{
				matrix[i] = pan[0] * path.gain / channels;
				matrix[channels + i] = pan[1] * path.gain / channels;
			}
		}
		playback.voice->SetOutputMatrix(output, channels, 2, matrix);
		XAUDIO2_FILTER_PARAMETERS filter{ LowPassFilter, XAUDIO2_MAX_FILTER_FREQUENCY, 1.0f };
		if (path.cutoffHz > 0) filter.Frequency = XAudio2CutoffFrequencyToRadians(path.cutoffHz, 44100);
		playback.voice->SetOutputFilterParameters(output, &filter);
	};
	route(playback.spatial->Direct(), mSESubmix);
	route(playback.spatial->Bend(), mBendSubmix);
}

/**
 * @details
 * - 空間音にはフィルター付きの二つの出力先を用意し、再生前に定位を確定する。
 * - 接地音のバッファを選び、再生に成功した音だけを管理対象に加える。
 */
void XAudio2Backend::PlaySE(SELabel label, float volume, const void* ownerKey,
	FootstepSurface surface, std::unique_ptr<SpatialSound> spatial)
{
	if (!mXAudio2 || !mSESubmix || !mBendSubmix) return;
	const auto index = static_cast<size_t>(label);
	if (index >= EnumUtility::GetCount<SELabel>()) return;
	CleanupFinishedSEVoices(label);
	const auto& format = mSEWfx[index].Format;
	if (!format.nChannels || !mSEBuffer[index].pAudioData) return;
	if (format.nChannels > 2) spatial.reset();

	SEVoice playback{ nullptr, ownerKey, true, std::move(spatial) };
	if (playback.spatial)
	{
		// 一つの音を二方向へ送ることで、停止・再開・ループでも経路間に再生ずれが生じない。
		XAUDIO2_SEND_DESCRIPTOR routes[] = {
			{ XAUDIO2_SEND_USEFILTER, mSESubmix },
			{ XAUDIO2_SEND_USEFILTER, mBendSubmix }
		};
		XAUDIO2_VOICE_SENDS sends{ 2, routes };
		if (FAILED(mXAudio2->CreateSourceVoice(&playback.voice, &format, 0,
			XAUDIO2_DEFAULT_FREQ_RATIO, nullptr, &sends))) return;
		const auto listener = SpatialSound::Listener();
		playback.spatial->Update(listener, 0);
		ApplySpatial(playback, listener, format.nChannels);
	}
	else if (FAILED(CreateSubmixedSourceVoice(&playback.voice, format, mSESubmix))) return;

	playback.voice->SetVolume(std::clamp(volume, 0.0f, 1.0f));
	const auto buffer = FootstepBuffer(label, surface);
	if (FAILED(playback.voice->SubmitSourceBuffer(&buffer)) || FAILED(playback.voice->Start(0)))
	{
		playback.voice->DestroyVoice();
		return;
	}
	mSEVoices[index].push_back(std::move(playback));
}

/**
 * @brief 同じラベルのSEを通常停止し、ゲーム内ポーズの再開対象から外す
 * @param label 停止するSE
 */
void XAudio2Backend::StopSE(SELabel label)
{
	const int labelIndex = static_cast<int>(label);
	if (labelIndex < 0 || labelIndex >= static_cast<int>(EnumUtility::GetCount<SELabel>()))
	{
		return;
	}

	for (auto& playback : mSEVoices[labelIndex])
	{
		if (!playback.voice) continue;

		// ポーズで停止済みなら、再開リストから外すことで通常停止と同じ扱いになる。
		if (std::erase(mPausedVoices, playback.voice) != 0 || SUCCEEDED(playback.voice->Stop()))
		{
			playback.isPlaying = false;
		}
	}
}

void XAudio2Backend::StopSE(SELabel label, const void* ownerKey)
{
	const int labelIndex = static_cast<int>(label);
	if (labelIndex < 0 || labelIndex >= static_cast<int>(EnumUtility::GetCount<SELabel>()))
	{
		return;
	}

	// 無限ループ中の現在のバッファはFlush後も残り得るため、対象Voice自体を破棄して確実に止める。
	std::erase_if(mSEVoices[labelIndex], [this, ownerKey](const SEVoice& playback)
		{
			if (playback.ownerKey != ownerKey)
			{
				return false;
			}
			ReleaseSourceVoice(playback.voice);
			return true;
		});
}

/**
 * @details
 * - 新しい再生から順にラベルと発生元を照合する。
 * - 分配行列を読み戻し、左右それぞれの入力チャンネル分を合算する。
 */
std::array<float, 2> XAudio2Backend::GetDirectLevels(SELabel label, const void* ownerKey) const
{
	const size_t index = static_cast<size_t>(label);
	if (index >= EnumUtility::GetCount<SELabel>()) return {};
	const auto& voices = mSEVoices[index];
	for (auto it = voices.rbegin(); it != voices.rend(); ++it)
	{
		if (!it->isPlaying || !it->spatial || it->ownerKey != ownerKey) continue;
		const UINT32 channels = mSEWfx[index].Format.nChannels;
		float matrix[4]{};
		it->voice->GetOutputMatrix(mSESubmix, channels, 2, matrix);
		return { matrix[0] * channels, matrix[channels] * channels };
	}
	return {};
}

bool XAudio2Backend::IsSEPlaying(SELabel label, const void* ownerKey) const
{
	const int labelIndex = static_cast<int>(label);
	if (labelIndex < 0 || labelIndex >= static_cast<int>(EnumUtility::GetCount<SELabel>()))
	{
		return false;
	}

	for (const auto& playback : mSEVoices[labelIndex])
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

/**
 * @brief 同じラベルのSEを個別に再開し、ゲーム内ポーズの再開対象から外す
 * @param label 再開するSE
 */
void XAudio2Backend::ResumeSE(SELabel label)
{
	const int labelIndex = static_cast<int>(label);
	if (labelIndex < 0 || labelIndex >= static_cast<int>(EnumUtility::GetCount<SELabel>()))
	{
		return;
	}

	for (auto& playback : mSEVoices[labelIndex])
	{
		if (playback.voice && SUCCEEDED(playback.voice->Start()))
		{
			playback.isPlaying = true;
			std::erase(mPausedVoices, playback.voice);
		}
	}
}

/**
 * @brief 再生が終了したSEのSourceVoiceを破棄する
 *
 * @param label 整理するSEの種類
 */
void XAudio2Backend::CleanupFinishedSEVoices(SELabel label)
{
	auto& voices = mSEVoices[static_cast<int>(label)];

	std::erase_if(voices, [this](const SEVoice& playback)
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

			ReleaseSourceVoice(voice);
			return true;
		});
}


//=============================================================================
// 音量調整
//=============================================================================
void XAudio2Backend::SetMasterVolume(float volume)
{

	if (mMasteringVoice) mMasteringVoice->SetVolume(volume);
}

void XAudio2Backend::SetBGMVolume(float volume)
{
	if (mBGMSubmix)
	{
		mBGMSubmix->SetVolume(volume);
	}
}

void XAudio2Backend::SetBGMVoiceVolume(BGMLabel label, float volume)
{
	IXAudio2SourceVoice* voice = mBGMVoice[static_cast<int>(label)];
	if (voice)
	{
		// フェードは0～1のまま進め、曲ごとの基準音量はここで掛ける。
		// こうすることで、フェードの長さや全体のBGM音量（Submix）の調整と、曲ごとの音量差を別々に扱える。
		voice->SetVolume(volume * mBGMParam[static_cast<int>(label)].baseVolume);
	}
}

float XAudio2Backend::GetBGMVoiceVolume(BGMLabel label) const
{
	IXAudio2SourceVoice* voice = mBGMVoice[static_cast<int>(label)];
	if (!voice)
	{
		return 0.0f;
	}
	float volume = 0.0f;
	voice->GetVolume(&volume);
	return volume;
}

void XAudio2Backend::SetSEVolume(float volume)
{

	if (mSESubmix)
	{
		mSESubmix->SetVolume(volume);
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
