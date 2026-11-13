#ifndef VIGNETTE_HLSLI
#define VIGNETTE_HLSLI

struct VignetteSettings
{
    uint vignetteEnabled;
    float intensity;
    float smoothness;
    float radius;
    float3 color;
};

/**
 * @brief 被ダメージを表す色付きビネットの設定
 *
 * 保存対象の通常のビネットとは別に、ScreenEffectStateの値を毎フレーム受け取る。
 * C++側でfloat3の直後にfloatを詰め、16バイト単位の配置をHLSLと一致させている。
 */
struct DamageVignetteSettings
{
    float3 color;       // 画面端へ近づける色
    float intensity;    // 0で無効。1を超えると色が最大になる範囲が中央へ広がる
    float radius;       // 色が付き始める画面中央からの距離。負の値で中央まで色が付く
    float smoothness;   // 色が付き始めてから最大になるまでの距離の幅
    float2 padding;
};

/**
 * @brief 画面中央からの距離に応じて、周辺部を指定色へ近づける
 * @param color 入力されたシーン色
 * @param uv フルスクリーンテクスチャのUV座標
 * @param intensity 周辺部を指定色へ近づける強さ。1を超えると指定色そのものになる範囲が中央へ広がる
 * @param smoothness 指定色が混ざり始めてから最大になるまでの境界の滑らかさ
 * @param radius 指定色が混ざり始める中央からの距離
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
    return lerp(color, vignetteColor, vignetteAmount);
}

#endif
