#include "CommonUI.hlsli"

#define TWO_PI 6.28318531f

Texture2D mainTexture : register(t0);
SamplerState samplerState : register(s0);

cbuffer RadialFillBuffer : register(b8)
{
    float fillRatio;        // 描く割合（0～1）
    float3 fillPadding;
};

/**
 * @brief 画像の中心を基準に、6時の位置から時計回りに指定の割合だけ画像を描く
 * @param input 四角形のUVと頂点カラー
 * @return 画像の色に頂点カラーを掛けた色。割合を超えた部分は描かない
 */
float4 main(PSInput input) : SV_TARGET
{
    float4 color = mainTexture.Sample(samplerState, input.uv) * input.color;

    // 画像の中心を原点とする座標へ直す。
    float2 centerOffset = input.uv - 0.5f;

    // UVのVは下向きなので、atan2へ(-x, y)を渡すと、6時を0として時計回りに増える角度になる。
    float angle = atan2(-centerOffset.x, centerOffset.y);

    // 残量と比べられるよう、1周を1とする値へ直す。この時点では-0.5～0.5の範囲になる。
    float signedRatio = angle / TWO_PI;

    // 負の値を0.5～1へ折り返し、6時から時計回りに1周する間に0～1へ増える割合にする。
    float angleRatio = frac(signedRatio);

    // 残量を超えた角度のピクセルを捨てて、輪を欠けさせる。
    clip(fillRatio - angleRatio);

    return color;
}
