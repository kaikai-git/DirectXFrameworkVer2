#ifndef VIGNETTE_HLSLI
#define VIGNETTE_HLSLI

struct VignetteSettings
{
    uint gVignetteEnabled;
    float gIntensity;
    float gSmoothness;
    float gRadius;
    float3 gColor;
};

/**
 * @brief 画面中央からの距離に応じて周辺を暗くする
 * @param color 入力されたシーン色
 * @param uv フルスクリーンテクスチャのUV座標
 * @param intensity 周辺を暗くする強さ
 * @param smoothness 中央から暗くなるまでの境界の滑らかさ
 * @param radius 暗くなり始める中央からの距離
 * @param vignetteColor 周辺部へ補間するビネットの色
 * @return ビネット適用後のシーン色
 */
float3 ApplyVignette(
    float3 color,
    float2 uv,
    float intensity,
    float smoothness,
    float radius,
    float3 vignetteColor)
{
    // 中央を(0.5,0.5)から(0,0)へ変換　UVを画面中央が原点になる-1～1の座標へ変換し、中央からの距離を求める。
    const float2 centeredUv = uv * 2.0f - 1.0f;
    const float distanceFromCenter = length(centeredUv);

    // smoothstepの区間が逆転しないよう、境界幅には最小値を設ける。
    const float edgeWidth = max(smoothness, 0.0001f);
    const float edge = smoothstep(
        radius,
        radius + edgeWidth,
        distanceFromCenter);

    // 強度を周辺部分だけへ適用し、黒を含む指定色へ滑らかに補間する。
    // 初期値を黒にすることで、従来の暗転ビネットと同じ見た目を維持する。
    const float vignetteAmount = saturate(edge * intensity);
    float outColor = lerp(color, vignetteColor, vignetteAmount);
    return outColor;
}

#endif
