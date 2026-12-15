#pragma once
#include "BGMFader.h"
#include "XAudio2Backend.h"
#include <array>

class GameObject;

class SoundManager
{
private:
	// 初回のSwitchBGMでも停止対象が未初期化にならないよう、既存ラベルで初期化する。
	BGMLabel mPlayingBGMLabel = BGMLabel::Environment;
	SoundManager();
	~SoundManager();
	XAudio2Backend mSound;
	BGMFader mBGMFader;
	std::array<bool, static_cast<std::size_t>(EnumUtility::GetCount<BGMLabel>())> mBGMPlaying = {};
public:
	SoundManager(const SoundManager&) = delete;
	SoundManager& operator = (const SoundManager&) = delete;

	/**
	 * @brief 指定したBGMを先頭から再生し、必要なら無音から立ち上げる
	 * @param label 再生するBGM
	 * @param fadeInSeconds 音量1までの秒数。0なら即時に再生する
	 */
	void PlayBGM(BGMLabel label, float fadeInSeconds = 0.0f);
	/**
	 * @brief 停止していたBGMを再開し、通常音量へ戻す
	 * @param label 再開するBGM
	 */
	void ResumeBGM(BGMLabel label);
	/**
	 * @brief 指定したBGMを無音まで下げて停止する
	 * @param label 停止するBGM
	 * @param fadeOutSeconds 停止までの秒数。0なら即時に停止する
	 */
	void StopBGM(BGMLabel label, float fadeOutSeconds = 0.0f);
	/** @brief Play停止時などに全BGMを停止し、次の再生へフェード状態を持ち越さない */
	void StopAllBGM();
	/** @brief 全BGM・SEの再生位置を保持して一時停止する */
	void PauseAll() { mSound.PauseAll(); }
	/**
	 * @brief 一時停止した音声を続きから再開する
	 * @return 音声エンジンを再開できた場合はtrue
	 */
	bool ResumeAll() { return mSound.ResumeAll(); }
	/** @brief 全音声を破棄し、ポーズの再開対象とBGMのフェードをリセットする */
	void StopAll();
	/**
	 * @brief 現在鳴っているBGM・SEを、再生位置を保持したまま一時停止する
	 * @return ゲーム音を一時停止できた場合はtrue
	 */
	bool PauseGameAudio();
	/**
	 * @brief ゲーム内ポーズで止めていた音を続きから再開する
	 * @return ゲーム音を再開できた場合はtrue
	 */
	bool ResumeGameAudio() { return mSound.ResumeGameAudio(); }

	/**
	 * @brief 再生中の曲と次の曲を同時にフェードさせて切り替える
	 * @param label 次に再生するBGM
	 * @param fadeSeconds 切り替えに使う秒数。0なら即時に切り替える
	 */
	void SwitchBGM(BGMLabel label, float fadeSeconds = 0.0f);
	/**
	 * @brief 再生中の全BGMを無音まで下げて停止する
	 * @param seconds 停止までの秒数
	 */
	void FadeOutAllBGM(float seconds);
	bool IsBGMPlaying(BGMLabel label) const { return mBGMPlaying[static_cast<std::size_t>(label)]; }	//フェードアウト中も含め、停止していないか
	float GetBGMVolume(BGMLabel label) const { return mBGMFader.GetVolume(label); }	//フェードによる現在の曲ごとの音量（0～1）

	/**
	 * @brief 効果音の基準音量に呼び出し側の倍率を掛けて再生する
	 * @param label 効果音の種類
	 * @param volumeMultiplier イベント固有の倍率
	 * @param source 発生元
	 * @param surface 接地した床材
	 * @param spatial 位置と伝播経路。画面の操作音では空
	 */
	void PlaySE(SELabel label, float volumeMultiplier = 1.0f, const GameObject* source = nullptr,
		FootstepSurface surface = FootstepSurface::Original, std::unique_ptr<SpatialSound> spatial = nullptr);
	void ResumeSE(SELabel label);
	void StopSE(SELabel label, const GameObject* source = nullptr);
	/**
	 * @brief 指定した発生元が再生中のSEを確認する
	 * @param label 確認するSEの種類
	 * @param source 再生元のゲームオブジェクト
	 * @return 指定した発生元のSEが再生中ならtrue
	 */
	bool IsSEPlaying(SELabel label, const GameObject* source) const;
	/**
	 * @brief 対象の空間音が左右のスピーカーへ送られる割合を確認する
	 * @param label 効果音の種類
	 * @param source 発生元
	 * @return 直接音の左右の出力係数
	 */
	std::array<float, 2> GetDirectLevels(SELabel label, const GameObject* source) const
	{
		return mSound.GetDirectLevels(label, source);
	}
	/**
	 * @brief Play中の経過時間で音量を進め、無音になったBGMを停止する
	 * @param deltaTime 前回更新からの経過秒数
	 */
	void Update(float deltaTime);

	void SetMasterVolume(float volume);
	void SetBGMVolume(float volume);
	void SetSEVolume(float volume);


	static SoundManager& GetInstance()
	{
		static SoundManager instance;
		return instance;
	}
};

