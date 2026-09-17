#include "PostProcess.hlsli"
#include "ColorGrading.hlsli"
#include "../Vignette.hlsli"
#include "../VHS.hlsli"

Texture2D gSceneTexture : register(t0);
SamplerState gSamplerState : register(s0);

cbuffer PostProcessBuffer : register(b5)
{
    uint gPostProcessEnabled;
    ColorGradingSettings colorGrading;
    VignetteSettings vignette;
    VHSSettings vhs;
}



/**
 * @brief 各エフェクトの適用順を管理し、色補正後に走査線とノイズを重ねる従来の見た目を維持する
 * @param input 全画面描画用の頂点シェーダー出力
 * @return ポストエフェクト適用後のシーン色
 */
float4 main(VS_OUT input) : SV_TARGET
{
    if (gPostProcessEnabled == 0)
    {
        return gSceneTexture.Sample(
            gSamplerState,
            input.uv);
    }

    float4 color;

    if (vhs.gVHSEnabled != 0)
    {
        color = SampleVHS(
            gSceneTexture,
            gSamplerState,
            input.uv,
            vhs);
    }
    else
    {
        color = gSceneTexture.Sample(
            gSamplerState,
            input.uv);
    }
   

    //カラーグレーディング
    if (colorGrading.gColorGradingEnabled != 0)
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
    if (vignette.gVignetteEnabled != 0)
    {
        color.rgb = ApplyVignette(
            color.rgb,
            input.uv,
            vignette.gIntensity,
            vignette.gSmoothness,
            vignette.gRadius,
            vignette.gColor);
    }

    // 色補正とビネットの後に重ねることで、走査線とノイズ自体はそれらの影響を受けない。
    if (vhs.gVHSEnabled != 0)
    {
        color.rgb = ApplyVHSScanlinesAndNoise(
            color.rgb,
            input.uv,
            vhs.gNoiseIntensity,
            vhs.gScanlineIntensity,
            vhs.gScanlineFrequency,
            vhs.gTime);
    }

    return color;
}
