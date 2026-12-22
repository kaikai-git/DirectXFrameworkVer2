#pragma once

#include "SoundTypes.h"
#include <array>
#include <cstddef>

class BGMFader
{
private:
	struct FadeState
	{
		float volume = 0.0f;
		float targetVolume = 0.0f;
		float changePerSecond = 0.0f;
		bool stopWhenDone = false;
		bool stopRequested = false;
	};

	std::array<FadeState, static_cast<std::size_t>(EnumUtility::GetCount<BGMLabel>())> mStates = {};

public:
	/**
	 * @brief 現在の音量から目標へ移行し、必要なら到達後の停止を予約する
	 * @param label 対象のBGM
	 * @param targetVolume 0から1の範囲に収める目標音量
	 * @param seconds 目標に到達するまでの秒数。0以下なら即時反映する
	 * @param stopWhenDone 無音に到達した後に停止を要求するか
	 */
	void StartFade(BGMLabel label, float targetVolume, float seconds, bool stopWhenDone);

	/**
	 * @brief 以前のフェードと停止予約を取り消して音量を確定する
	 * @param label 対象のBGM
	 * @param volume 0から1の範囲に収める音量
	 */
	void SetVolumeImmediately(BGMLabel label, float volume);

	/**
	 * @brief 再生時間に合わせて各BGMの音量を目標へ進める
	 * @param deltaTime 前回更新からの経過秒数
	 */
	void Update(float deltaTime);

	/**
	 * @brief 指定したBGMの現在の音量を取得する
	 * @param label 対象のBGM
	 * @return 現在の音量
	 */
	float GetVolume(BGMLabel label) const;

	/**
	 * @brief 無音に到達したBGMの停止要求を一度だけ取り出す
	 * @param label 対象のBGM
	 * @return 未消費の停止要求があればtrue
	 */
	bool ConsumeStopRequest(BGMLabel label);

	/**
	 * @brief 指定したBGMが停止付きフェードの途中か判定する
	 * @param label 対象のBGM
	 * @return 停止付きフェードまたは未消費の停止要求があればtrue
	 */
	bool IsStopping(BGMLabel label) const;

	/** @brief 再生セッションをまたいで音量や停止予約を持ち越さないよう全状態を消す */
	void Reset();
};
