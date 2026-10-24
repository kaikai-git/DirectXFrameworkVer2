#include "PostProcess.hlsli"
#include "ColorGrading.hlsli"
#include "Vignette.hlsli"
#include "VHS.hlsli"
#include "VisionBlur.hlsli"

Texture2D gSceneTexture : register(t0);
SamplerState gSamplerState : register(s0);

cbuffer PostProcessBuffer : register(b5)
{
    uint gPostProcessEnabled;
    ColorGradingSettings colorGrading;
    VignetteSettings vignette;
    VHSSettings vhs;
    VisionBlurSettings visionBlur;
}

/**
 * @brief 画像効果を加える前のシーン色を、VHSの歪みと色収差の有無に応じて取得する
 * @param uv 画面テクスチャのUV座標
 * @param useVHS VHSの歪みと色収差を反映する場合true
 * @return 取得したシーン色
 */
float4 SampleSceneColor(float2 uv, bool useVHS)
{
    // fxcは途中のreturnを含む関数で戻り値を未初期化と誤検知するため、結果を一つの変数へまとめて返す。
    float4 color;
    if (useVHS)
    {
        color = SampleVHS(
            gSceneTexture,
            gSamplerState,
            uv,
            vhs);
    }
    else
    {
        color = gSceneTexture.Sample(
            gSamplerState,
            uv);
    }
    return color;
}

/**
 * @brief 視界ぼかしが有効な間だけ周囲の色を重み付き平均し、ピントの合っていない見え方を作る
 * @param input 全画面描画用の頂点シェーダー出力
 * @param useVHS VHSの歪みと色収差を反映する場合true
 * @return ぼかし適用後のシーン色
 */
float4 SampleSceneWithVisionBlur(VS_OUT input, bool useVHS)
{
    float4 color = SampleSceneColor(input.uv, useVHS);

    // 強さは定数バッファの値で全ピクセル共通のため、この分岐でピクセル間の処理が分かれることはない。
    // 通常プレイ中は追加の参照を丸ごと省き、演出のない場面の負荷を増やさない。
    if (visionBlur.gStrength > 0.0f)
    {
        uint width;
        uint height;
        gSceneTexture.GetDimensions(width, height);
        const float2 texelSize = 1.0f / float2(width, height);

        // 半径は1080p基準の値として受け取り、画面が小さく縮められた場合も同じ割合だけぼかす。
        const float resolutionScale = height / VISION_BLUR_REFERENCE_HEIGHT;
        const float radiusPixels = CalculateVisionBlurRadius(input.uv, visionBlur.gStrength, visionBlur.gMaxRadiusPixels) * resolutionScale;
        const float rotation = CalculateVisionBlurRotation(input.position.xy);

        // 中心の色を重み1で含め、半径が0に近づいたときに元の色へ連続的に戻るようにする。
        float4 sum = color;
        float weightSum = 1.0f;

        [unroll]
        for (int i = 0; i < VISION_BLUR_SAMPLE_COUNT; ++i)
        {
            // ピクセル単位の半径をUVへ換算する。サンプラーがClampなので画面外は端の色で補われる。
            const float2 offset = CalculateVisionBlurOffset(i, rotation) * radiusPixels * texelSize;
            const float weight = CalculateVisionBlurWeight(i);

            // 各参照点にもVHSの歪みと色収差を適用し、ぼかしが消えた瞬間に色ずれが急に現れないようにする。
            sum += SampleSceneColor(input.uv + offset, useVHS) * weight;
            weightSum += weight;
        }

        color = sum / weightSum;
    }

    return color;
}

/**
 * @brief 各エフェクトの適用順を管理し、色補正後に走査線とノイズを重ねる従来の見た目を維持する
 * @param input 全画面描画用の頂点シェーダー出力
 * @return ポストエフェクト適用後のシーン色
 */
float4 main(VS_OUT input) : SV_TARGET
{
    const bool postProcessEnabled = gPostProcessEnabled != 0;

    // 視界ぼかしはゲーム演出の一部なので、画質設定でポストプロセスを切っていても適用する。
    // 画像効果が無効な場合はVHSを使わず、従来どおりシーン色をそのまま返す。
    float4 color = SampleSceneWithVisionBlur(input, postProcessEnabled && vhs.gVHSEnabled != 0);
    if (!postProcessEnabled)
    {
        return color;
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
    // ぼかしの後に重ねるため、ノイズの粒はぼけずに残り、映像の質感を保てる。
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
