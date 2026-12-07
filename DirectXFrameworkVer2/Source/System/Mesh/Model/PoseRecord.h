#pragma once

#include "AnimationEvent.h"
#include <SimpleMath.h>
#include <cstdint>

/** @brief 姿勢を計算したときの現在のクリップ。クリップを再読込しても、描画した時点の時刻と区間を保持する */
struct PosedClipTime
{
	std::string clipKey;
	float clipDuration = 0.0f;
	std::optional<AnimationTimeRange> hitboxRange;
	float playbackTime = 0.0f;	///< カーブ適用前の秒数。ためと再生停止を区別する
	float clipTime = 0.0f;
	float weight = 0.0f;
	bool isLooping = false;
	bool hasReachedEnd = false;	///< シークでは立てず、ループしない自然再生で終端に達したときだけ立てる
};

/** @brief スキニングで評価した姿勢と同時に確定した再生情報 */
struct PoseRecord
{
	std::uint64_t serial = 0;	///< 0はまだ評価されていない姿勢
	std::uint64_t continuityId = 0;	///< シークや再生の切り直しをまたいで骨を補間しないための番号
	DirectX::SimpleMath::Matrix modelToWorld = DirectX::SimpleMath::Matrix::Identity;
	std::optional<PosedClipTime> currentClipTime;	///< フェード中は切り替え先を記録する。クリップがないときは空
};
