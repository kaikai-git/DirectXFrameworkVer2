#include "CommonImage.hlsli"
Texture2D flameTexture : register(t0);
SamplerState flameSampler : register(s0);

cbuffer FlameBuffer : register(b8)
{
    float2 uvScale;
    float2 uvA;
    float2 uvB;
    float frameBlend;
    float brightness;
    float3 tint;
    float padding;
};

/** @brief 隣接コマを混ぜた自発光色と加算量を返す @param input 板ポリゴンのUV @return 色味を掛けたRGBと点火・揺れを含む加算量 */
float4 main(PSInput input) : SV_TARGET
{
    // 黒い余白を含めてコマ内を線形補間し、16コマでも時間方向の段差を目立たせない。
    float3 a = flameTexture.Sample(flameSampler, uvA + input.tex * uvScale).rgb;
    float3 b = flameTexture.Sample(flameSampler, uvB + input.tex * uvScale).rgb;
    // SRC_ALPHA / ONEの加算で黒は何も加えず、明るさだけをalphaで制御する。
    return float4(lerp(a, b, frameBlend) * tint, brightness);
}
