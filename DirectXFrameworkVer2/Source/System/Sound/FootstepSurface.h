#pragma once
#include <cstdint>
#include <span>
#include <vector>

/** @brief シーンに保存する床材。既存の番号を保つため追加は末尾に行う。 */
enum class FootstepSurface
{
	Original,
	Wood,
	Tile,
	Carpet,
	Metal,
	Concrete
};

/**
 * @brief 接地音に床材固有の減衰と共鳴を加える。元の足音の違いと左右の音声を保つ。
 * @param samples 入力の符号付き16ビットPCM
 * @param channels 交互に並んだチャンネル数
 * @param rate サンプル周波数
 * @param surface 接地した床の材質
 * @return 再生用のPCM。加工しない場合は空
 */
std::vector<int16_t> MakeFootstepSamples(std::span<const int16_t> samples,
	unsigned int channels, unsigned int rate, FootstepSurface surface);
