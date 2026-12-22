#pragma once

#include "AnimationEvent.h"
#include <SimpleMath.h>
#include <cstdint>

/** @brief ポーズを計算したときの現在のクリップ。クリップを再読込しても、ポーズを計算した時点の時刻と区間を保持する */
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

/** @brief ボーンのポーズを計算した時点の配置と再生情報 */
struct PoseRecord
{
	std::uint64_t serial = 0;	///< 0はまだ計算されていないポーズ
	std::uint64_t continuityId = 0;	///< シークや再生の切り直しをまたいでボーンを補間しないための番号
	DirectX::SimpleMath::Matrix modelToWorld = DirectX::SimpleMath::Matrix::Identity;
	std::optional<PosedClipTime> currentClipTime;	///< フェード中は切り替え先を記録する。クリップがないときは空
};
