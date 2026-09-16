#include "PostProcess.hlsli"
#include "ColorGrading.hlsli"
#include "../Vignette.hlsli"

Texture2D gSceneTexture : register(t0);
SamplerState gSamplerState : register(s0);

cbuffer PostProcessBuffer : register(b5)
{
    uint gPostProcessEnabled;
    // C++側のネストしたColor Gradingデータを16バイト境界から読む。
    float3 gPostProcessPadding;
    ColorGradingSettings colorGrading;
    VignetteSettings vignette;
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

    if (gPostProcessEnabled != 0 && vignette.gVignetteEnabled != 0)
    {
        color.rgb = ApplyVignette(
            color.rgb,
            input.uv,
            vignette.gIntensity,
            vignette.gSmoothness,
            vignette.gRadius,
            vignette.gColor);
    }
    
    return color;
}
