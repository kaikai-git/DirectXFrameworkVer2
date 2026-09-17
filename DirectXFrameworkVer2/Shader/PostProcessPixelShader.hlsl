#include "PostProcess.hlsli"
#include "ColorGrading.hlsli"
#include "../Vignette.hlsli"
#include "../VHS.hlsli"

Texture2D gSceneTexture : register(t0);
SamplerState gSamplerState : register(s0);

cbuffer PostProcessBuffer : register(b5)
{
    uint gPostProcessEnabled;
    // C++側のネストしたColor Gradingデータを16バイト境界から読む。
    float3 gPostProcessPadding;
    ColorGradingSettings colorGrading;
    VignetteSettings vignette;
    VHSSettings vhs;
}



float4 main(VS_OUT input) : SV_TARGET
{
    float2 sampleUv = input.uv;
    if (gPostProcessEnabled != 0 && vhs.gVHSEnabled != 0)
    {
        sampleUv = ApplyVHSDistortion(sampleUv, vhs.gDistortion, vhs.gTime);
    }

    float4 color = gSceneTexture.Sample(gSamplerState, sampleUv);

    if (gPostProcessEnabled != 0 && vhs.gVHSEnabled != 0 && vhs.gChromaticOffset > 0.0f)
    {
        // 赤と青を左右へ別々にずらし、アナログ映像の色にじみを作る。
        const float red = gSceneTexture.Sample(gSamplerState, saturate(sampleUv + float2(vhs.gChromaticOffset, 0.0f))).r;
        const float blue = gSceneTexture.Sample(gSamplerState,saturate(sampleUv - float2(vhs.gChromaticOffset, 0.0f))).b;
        color.rgb = float3(red, color.g, blue);
    }

    //カラーグレーディング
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

    //ビネット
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

    //VHS
    if (gPostProcessEnabled != 0 && vhs.gVHSEnabled != 0)
    {
        color.rgb = ApplyVHS(
            color.rgb,
            input.uv,
            vhs.gNoiseIntensity,
            vhs.gScanlineIntensity,
            vhs.gScanlineFrequency,
            vhs.gTime);
    }
    
    return color;
}
