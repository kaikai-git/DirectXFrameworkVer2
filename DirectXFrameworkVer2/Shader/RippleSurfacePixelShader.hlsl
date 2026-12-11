#include "CommonModel.hlsli"

// RippleSurfaceのMaxRipplesと定数バッファの配置をそろえる。
#define MAX_RIPPLES 8

cbuffer RippleSurfaceBuffer : register(b9)
{
    float3 rippleCameraPosition;
    float waveSpeed;
    float3 surfaceAxisX;
    float wavelength;
    float3 surfaceAxisZ;
    float amplitude;
    float3 surfaceColor;
    float decay;
    float2 surfaceSize;
    float gloss;
    float specular;
    float lifetime;
    int rippleCount;
    float2 ripplePadding;
    float4 ripples[MAX_RIPPLES];
};

/**
 * @brief 各着水点から外へ進む波の勾配を液面上の二軸で合成する
 * @param uv 液面上のUV
 * @return 波の高さが表面の二軸に沿って変わる割合
 * @details
 * - 波の先端から3波長の区間だけを評価し、経過時間に応じて振幅を減衰させる
 * - 正弦波と包絡線の積を距離で微分し、着水点からの方向を掛けて合計する
 */
float2 CalculateRippleSlope(float2 uv)
{
    const float Pi = 3.14159265f;
    const float Tau = 2.0f * Pi;
    float2 slope = 0.0f;
    [loop]
    for (int index = 0; index < rippleCount; ++index)
    {
        const float4 ripple = ripples[index];
        // UVを面の実寸に戻すことで、縦長の血だまりでも波は円形に広がる。
        const float2 offset = (uv - ripple.xy) * surfaceSize;
        const float radius = length(offset);
        const float wavePosition = (radius - waveSpeed * ripple.z) / wavelength;
        if (wavePosition <= -3.0f || wavePosition >= 0.0f)
        {
            continue;
        }

        // 両端で高さと勾配が0になる包絡線で、波の先端と後端に継ぎ目が出るのを防ぐ。
        const float windowAngle = Pi * (wavePosition + 3.0f) / 3.0f;
        const float windowSin = sin(windowAngle);
        const float envelope = windowSin * windowSin;
        const float envelopeSlope = (Pi / 3.0f) * sin(2.0f * windowAngle);
        const float phase = Tau * wavePosition;
        const float fade = exp(-decay * ripple.z) * (1.0f - smoothstep(lifetime * 0.75f, lifetime, ripple.z));
        const float radialSlope = amplitude * fade *
            (envelope * Tau * cos(phase) + envelopeSlope * sin(phase)) / wavelength;
        // 中心では波面の向きが定まらないため、ゼロ除算を避けながら勾配を0へ近づける。
        slope += radialSlope * offset / max(radius, 0.001f);
    }
    return slope;
}

/**
 * @brief 暗い液面に、波紋で変化する鏡面ハイライトを描く
 * @param input モデル用頂点シェーダーから受け取った液面上の位置とUV
 * @return 液面の色
 * @details
 * - 液面を楕円に切り抜き、合成した波の勾配から法線を求める
 * - 既存のライト定数で直接光と鏡面ハイライトを計算する
 */
float4 main(PSInput input) : SV_TARGET
{
    const float2 centeredUV = input.tex - 0.5f;
    const float radiusSquared = dot(centeredUV, centeredUV);
    clip(0.25f - radiusSquared);

    const float2 slope = CalculateRippleSlope(input.tex);
    const float3 normal = normalize(normalize(input.worldNormal) - surfaceAxisX * slope.x - surfaceAxisZ * slope.y);
    const float3 towardCamera = rippleCameraPosition - input.worldPosition;
    const float3 viewDirection = towardCamera / max(length(towardCamera), 0.001f);
    const float grazing = 1.0f - saturate(dot(normal, viewDirection));
    const float reflectance = 0.25f + 0.75f * pow(grazing, 5.0f);
    const float rim = smoothstep(0.16f, 0.25f, radiusSquared);
    const float3 pigment = surfaceColor * lerp(0.46f, 0.82f, rim);
    float3 color = pigment * (0.16f + ambientColor * ambientIntensity);
    [loop]
    for (int index = 0; index < lightCount; ++index)
    {
        float3 lightDirection;
        float attenuation;
        if (!TryCalculateLightFalloff(index, input.worldPosition, lightDirection, attenuation))
        {
            continue;
        }
        if (lights[index].type == LIGHT_TYPE_SPOT)
        {
            attenuation *= CalculateSpotFactor(index, lightDirection);
        }

        // 波紋で傾いた法線から正反射方向を求め、カメラに反射光が届く角度だけ光沢を加える。
        const float diffuse = saturate(dot(normal, lightDirection));
        const float3 reflectedLight = reflect(-lightDirection, normal);
        const float shine = pow(saturate(dot(reflectedLight, viewDirection)), gloss) * reflectance * specular;
        color += attenuation * lights[index].color * lights[index].intensity * (diffuse * pigment + shine);
    }
    return float4(color, 1.0f);
}
