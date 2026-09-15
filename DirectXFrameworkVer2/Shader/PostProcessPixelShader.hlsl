#include "PostProcess.hlsli"
#include "ColorGrading.hlsli"

Texture2D gSceneTexture : register(t0);
SamplerState gSamplerState : register(s0);

cbuffer PostProcessBuffer : register(b5)
{
    uint gPostProcessEnabled;
    // C++側のネストしたColor Gradingデータを16バイト境界から読む。
    float3 gPostProcessPadding;
    ColorGradingSettings colorGrading;
}



float4 main(VS_OUT input) : SV_TARGET
{
    float4 color = gSceneTexture.Sample(gSamplerState, input.uv);

    if (gPostProcessEnabled != 0 && colorGrading.gColorGradingEnabled != 0)
    {
        color.rgb = ApplyColorGrading(
            color.rgb,
            colorGrading.gExposure,
            colorGrading.gContrast,
            colorGrading.gSaturation,
            colorGrading.gGamma,
            colorGrading.gTint);
    }
    
    return color;
}
