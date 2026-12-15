#pragma once

#include <xaudio2.h>
#include <x3daudio.h>
#include <memory>
#include <map>
#include "SpatialSound.h"
#include "FootstepSurface.h"
#include <array>
#include <string>
#include "SoundTypes.h"
#include <vector>

class XAudio2Backend {
private:
	struct SEVoice
	{
		IXAudio2SourceVoice* voice = nullptr;
		const void* ownerKey = nullptr;
		bool isPlaying = false;	// 通常再生・停止で更新する。ゲーム内ポーズはmPausedVoicesで扱う。
		std::unique_ptr<SpatialSound> spatial;
	};

	// パラメータ構造体
	// 既定値付きのメンバーを持たせるため、typedefの無名構造体ではなく名前付きの構造体にする
	struct Param
	{
		std::string assetKey;	// AssetRegistryへ登録された音声アセット名
		bool loop;			// trueでループ。通常BGMはture、SEはfalse。
		// 素材ごとの音量差をそろえる倍率。フェードによる0～1の音量にこの値を掛けて再生する
		float baseVolume = 1.0f;
	};

	// enumの並びと同じ順序で登録し、ラベルから再生するアセットを一意に決める。
	Param mBGMParam[static_cast<int>(EnumUtility::GetCount<BGMLabel>())] =
	{
		{"BGM_Test", true},
		{"BGM_TitleA", true},
		{"BGM_TitleB", true},
		{"BGM_TitleC", true},
		{"BGM_Chace", true},
		{"BGM_Game", true, 0.1f},	
	};

	IXAudio2* mXAudio2 = NULL;
	bool mEnginePaused = false;
	IXAudio2MasteringVoice* mMasteringVoice = NULL;
	IXAudio2SubmixVoice* mBGMSubmix = NULL;
	IXAudio2SubmixVoice* mSESubmix = NULL;
	IXAudio2SubmixVoice* mBendSubmix = nullptr;
	X3DAUDIO_HANDLE mSpatialHandle{};
	// 再生中にPCMの先頭アドレスが変わらないよう、初回のみ生成して解放まで保持する。
	std::map<std::pair<SELabel, FootstepSurface>, std::vector<int16_t>> mFootsteps;
	/**
	 * @brief 定位と経路別のローパスフィルターを同じ再生位置に適用する
	 * @param playback 更新する再生状態
	 * @param listener 主観カメラの位置と姿勢
	 * @param channels 元の音声のチャンネル数
	 */
	void ApplySpatial(SEVoice& playback, const SoundListener& listener, UINT32 channels);
	/**
	 * @brief 床の響きを加えた音を取得する。未対応の形式では元のバッファを返す
	 * @param label 接地音の種類
	 * @param surface 床材
	 * @return 再生中は本体が保持する音声バッファ
	 */
	XAUDIO2_BUFFER FootstepBuffer(SELabel label, FootstepSurface surface);

	IXAudio2SourceVoice* mBGMVoice[static_cast<int>(EnumUtility::GetCount<BGMLabel>())] = {};
	std::vector<SEVoice> mSEVoices[static_cast<int>(EnumUtility::GetCount<SELabel>())];	//同じSEを同時に鳴らし、発生元ごとに停止できるようにする
	std::vector<IXAudio2SourceVoice*> mPausedVoices;	//ゲーム内ポーズで止め、解除時に再開するVoice

	WAVEFORMATEXTENSIBLE mBGMWfx[static_cast<int>(EnumUtility::GetCount<BGMLabel>())];
	WAVEFORMATEXTENSIBLE mSEWfx[static_cast<int>(EnumUtility::GetCount<SELabel>())];

	XAUDIO2_BUFFER mBGMBuffer[static_cast<int>(EnumUtility::GetCount<BGMLabel>())];
	XAUDIO2_BUFFER mSEBuffer[static_cast<int>(EnumUtility::GetCount<SELabel>())];

	BYTE* mBGMData[static_cast<int>(EnumUtility::GetCount<BGMLabel>())] = {};
	bool mMediaFoundationInitialized = false;
	bool mCOMInitialized = false;
	BYTE* mSEData[static_cast<int>(EnumUtility::GetCount<SELabel>())] = {};

	HRESULT FindChunk(HANDLE, DWORD, DWORD&, DWORD&);
	HRESULT ReadChunkData(HANDLE, void*, DWORD, DWORD);
	HRESULT LoadSoundAsset(
		const std::string& assetKey,
		bool loop,
		WAVEFORMATEXTENSIBLE& outFormat,
		BYTE*& outData,
		XAUDIO2_BUFFER& outBuffer);
	HRESULT CreateSubmixedSourceVoice(
		IXAudio2SourceVoice** outVoice,
		const WAVEFORMATEX& format,
		IXAudio2SubmixVoice* submix);
	void CleanupFinishedSEVoices(SELabel label);
	void ReleaseSourceVoice(IXAudio2SourceVoice* voice);

public:
	// ゲームループ開始前に呼び出すサウンドの初期化処理
	HRESULT Init(void);

	// ゲームループ終了後に呼び出すサウンドの解放処理
	void Uninit(void);
	/**
	 * @brief 再生済み音声を整理し、再生中の音だけを現在の視点へ追従させる
	 * @param deltaTime ゲーム内経過秒数
	 */
	void Update(float deltaTime = 0.0f);
	/** @brief 再生カーソルとバッファを保持したまま、音声エンジン全体を一時停止する */
	void PauseAll();
	/**
	 * @brief 一時停止前の位置から音声エンジンを再開する
	 * @return 再開できた場合、または一時停止していない場合はtrue
	 */
	bool ResumeAll();
	/** @brief 全BGM・SEのVoiceと再開対象の一覧を破棄する。エディタの音声エンジン停止は保持する */
	void StopAll();
	/**
	 * @brief 再生中のBGM・SEを止め、解除時の再開対象として記録する
	 * @param playingBGM ラベルごとに、BGMが再生中またはフェード中ならtrue
	 * @return 対象のVoiceをすべて停止できた場合はtrue
	 */
	bool PauseGameAudio(const std::array<bool, EnumUtility::GetCount<BGMLabel>()>& playingBGM);
	/**
	 * @brief ゲーム内ポーズで止めたVoiceを続きから再開する
	 * @return 対象のVoiceをすべて再開できた場合はtrue
	 */
	bool ResumeGameAudio();

	void PlayBGM(BGMLabel label);
	void ResumeBGM(BGMLabel label);
	void StopBGM(BGMLabel label);

	/**
	 * @brief 空間音だけを直接音・回折音の二経路へ送り、通常の効果音はそのまま再生する
	 * @param label 効果音の種類
	 * @param volume 基準音量を含めた倍率
	 * @param ownerKey 個別停止用の発生元
	 * @param surface 足音の材質
	 * @param spatial 空間音の経路。通常再生なら空
	 */
	void PlaySE(SELabel label, float volume = 1.0f, const void* ownerKey = nullptr,
		FootstepSurface surface = FootstepSurface::Original, std::unique_ptr<SpatialSound> spatial = nullptr);
	void ResumeSE(SELabel label);
	void StopSE(SELabel label);
	/**
	 * @brief 指定した発生元のSEを停止し、ループ中のVoiceも破棄する
	 * @param label 停止するSEの種類
	 * @param ownerKey 再生元を識別するキー
	 */
	void StopSE(SELabel label, const void* ownerKey);
	/**
	 * @brief 指定した発生元のSEが再生中か確認する
	 * @param label 確認するSEの種類
	 * @param ownerKey 再生元を識別するキー
	 * @return 対応する音声バッファが残っている場合はtrue
	 */
	bool IsSEPlaying(SELabel label, const void* ownerKey) const;
	/**
	 * @brief 直近の空間音について、直接音の左右の出力係数を取得する。デバッグと動作確認用。
	 * @param label 効果音の種類
	 * @param ownerKey 再生中の発生元
	 * @return 左右の係数。該当する音がなければ両方ゼロ
	 */
	std::array<float, 2> GetDirectLevels(SELabel label, const void* ownerKey) const;

	void SetMasterVolume(float volume);
	void SetBGMVolume(float volume);
	/**
	 * @brief 全体のBGM音量を保ったまま指定した曲だけの音量を変える
	 * @param label 対象のBGM
	 * @param volume フェードによる音量（0～1）。曲ごとの基準音量を掛けてSourceVoiceへ設定する
	 */
	void SetBGMVoiceVolume(BGMLabel label, float volume);
	/**
	 * @brief 指定した曲のSourceVoiceへ実際に設定されている音量を取得する
	 * @param label 対象のBGM
	 * @return 基準音量を掛けた後の音量。Voiceが無ければ0
	 */
	float GetBGMVoiceVolume(BGMLabel label) const;
	void SetSEVolume(float volume);
};
