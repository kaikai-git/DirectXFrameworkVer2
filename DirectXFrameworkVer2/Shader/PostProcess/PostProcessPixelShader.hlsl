#include "PostProcess.hlsli"
#include "ColorGrading.hlsli"
#include "Vignette.hlsli"
#include "VHS.hlsli"
#include "VisionBlur.hlsli"

Texture2D sceneTexture : register(t0);
SamplerState samplerState : register(s0);

cbuffer PostProcessBuffer : register(b5)
{
    uint postProcessEnabled;
    ColorGradingSettings colorGrading;
    VignetteSettings vignette;
    VHSSettings vhs;
    VisionBlurSettings visionBlur;
    DamageVignetteSettings damageVignette;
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
            sceneTexture,
            samplerState,
            uv,
            vhs);
    }
    else
    {
        color = sceneTexture.Sample(
            samplerState,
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
float4 SampleSceneWithVisionBlur(VSOutput input, bool useVHS)
{
    float4 color = SampleSceneColor(input.uv, useVHS);

    // 強さは定数バッファの値で全ピクセル共通のため、この分岐でピクセル間の処理が分かれることはない。
    // 通常プレイ中は追加の参照を丸ごと省き、演出のない場面の負荷を増やさない。
    if (visionBlur.strength > 0.0f)
    {
        uint width;
        uint height;
        sceneTexture.GetDimensions(width, height);
        const float2 texelSize = 1.0f / float2(width, height);

        // 半径は1080p基準の値として受け取り、画面が小さく縮められた場合も同じ割合だけぼかす。
        const float resolutionScale = height / VISION_BLUR_REFERENCE_HEIGHT;
        const float radiusPixels = CalculateVisionBlurRadius(input.uv, visionBlur.strength, visionBlur.maxRadiusPixels) * resolutionScale;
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
float4 main(VSOutput input) : SV_TARGET
{
    const bool isPostProcessEnabled = postProcessEnabled != 0;

    // 視界ぼかしはゲーム演出の一部なので、画質設定でポストプロセスを切っていても適用する。
    // 画像効果が無効な場合はVHSの歪みと色収差を使わず、シーン色をそのまま取得する。
    float4 color = SampleSceneWithVisionBlur(input, isPostProcessEnabled && vhs.vhsEnabled != 0);

    // 画質設定で切り替える画像効果。無効時は被ダメージの演出だけを加えたシーン色を返す。
    if (isPostProcessEnabled)
    {
        //カラーグレーディング
        if (colorGrading.colorGradingEnabled != 0)
        {
            color.rgb = ApplyColorGrading(
                color.rgb,
                colorGrading.exposure,
                colorGrading.contrast,
                colorGrading.saturation,
                colorGrading.gamma,
                colorGrading.tint);
        }

        //ビネット
        if (vignette.vignetteEnabled != 0)
        {
            color.rgb = ApplyVignette(
                color.rgb,
                input.uv,
                vignette.intensity,
                vignette.smoothness,
                vignette.radius,
                vignette.color);
        }
    }

    // 被ダメージのビネットは残り体力を伝えるゲーム演出なので、視界ぼかしと同じく画質設定に関係なく適用する。
    // 通常のビネットの後に重ね、暗くした周辺部の上からでも赤みがはっきり見えるようにする。
    // 強さは定数バッファの値で全ピクセル共通のため、無傷の間は分岐ごと処理を省ける。
    if (damageVignette.intensity > 0.0f)
    {
        color.rgb = ApplyVignette(
            color.rgb,
            input.uv,
            damageVignette.intensity,
            damageVignette.smoothness,
            damageVignette.radius,
            damageVignette.color);
    }

    // 色補正とビネットの後に重ねることで、走査線とノイズ自体はそれらの影響を受けない。
    // ぼかしの後に重ねるため、ノイズのパーティクルはぼけずに残り、映像の質感を保てる。
    if (isPostProcessEnabled && vhs.vhsEnabled != 0)
    {
        color.rgb = ApplyVHSScanlinesAndNoise(
            color.rgb,
            input.uv,
            vhs.noiseIntensity,
            vhs.scanlineIntensity,
            vhs.scanlineFrequency,
            vhs.time);
    }

    return color;
}
