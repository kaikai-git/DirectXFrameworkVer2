#include "PostProcess.hlsli"

Texture2D gSceneTexture : register(t0);
SamplerState gSamplerState : register(s0);

cbuffer PostProcessBuffer : register(b5)
{
    uint gPostProcessEnabled;
    float3 gPostProcessPadding;
}

float4 main(VS_OUT input) : SV_TARGET
{
    float4 color = gSceneTexture.Sample(gSamplerState, input.uv);

    if (gPostProcessEnabled != 0)
    {
        //まずモノクロに変換
        color.rgb = color.r * 0.3f + color.g * 0.6f + color.b * 0.1f;

        //緑色と青色の成分を下げて、全体に赤みがかかった画像とする
        color.g *= 0.7f;
        color.b *= 0.4f;
    }
    
    return color;
}
