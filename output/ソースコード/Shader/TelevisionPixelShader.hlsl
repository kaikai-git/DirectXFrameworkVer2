#include "CommonModel.hlsli"

cbuffer TelevisionBuffer : register(b7)
{
	float tvTime;
	float tvBrightness;
	float tvNoiseFramesPerSecond;
	float tvPadding;
};

/**
 * @brief 画面のパーティクルと更新フレームから砂嵐を決定し、同じ時刻の再描画では模様を変えない
 * @param cell 画面上のパーティクルの位置
 * @param frame 砂嵐の更新番号
 * @return 0から1の疑似乱数
 */
float StaticNoise(uint2 cell, uint frame)
{
	uint value = cell.x * 1973u + cell.y * 9277u + frame * 26699u + 911u;
	value ^= value >> 16;
	value *= 2246822519u;
	value ^= value >> 13;
	value *= 3266489917u;
	value ^= value >> 16;
	return float(value & 65535u) / 65535.0f;
}

/**
 * @brief 砂嵐と流れる明帯を画面UV内に描き、室内照明に左右されず発光して見せる
 * @param input 分離した画面メッシュの補間済みデータ
 * @return 点灯画面の色
 */
float4 main(PSInput input) : SV_TARGET
{
	float2 uv = saturate(input.tex);
	uint frame = (uint)floor(tvTime * tvNoiseFramesPerSecond);
	float noise = StaticNoise((uint2)floor(uv * float2(320.0f, 240.0f)), frame);

	// パーティクルの切り替えと走査線を別周期にし、単に静止画像が移動している印象を避ける。
	float scanline = 0.88f + 0.12f * sin(uv.y * 240.0f * 6.2831853f);
	float bandDistance = abs(frac(uv.y - tvTime * 0.15f) - 0.5f);
	float rollingBand = 1.0f - smoothstep(0.02f, 0.08f, bandDistance);
	float2 centered = uv * 2.0f - 1.0f;
	// 画面の周辺だけを緩やかに暗くし、ブラウン管の丸みを低面数でも感じられるようにする。
	float vignette = 1.0f - 0.32f * saturate(dot(centered, centered) * 0.5f);
	float signal = (0.08f + noise * 0.74f + rollingBand * 0.10f) * scanline * vignette;
	return float4(signal * tvBrightness * float3(0.94f, 1.0f, 0.96f), 1.0f);
}
