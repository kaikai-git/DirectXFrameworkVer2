// ガラス窓に使用するピクセルシェーダー
#include "CommonModel.hlsli"

Texture2D sceneColor : register(t0);
SamplerState sceneColorSampler : register(s2);

cbuffer WindowGlassBuffer : register(b8)
{
    float3 viewPosition;
    float transparency;
    float3 viewForward;
    float blurRadius;
    float3 tintColor;
    float grain;
    float3 surfaceColor;
    float glassPadding;
    float2 viewportSize;
    float2 projectionScale;
};

#define BLUR_TAP_COUNT 8
#define TWO_PI 6.28318531f
// カメラが窓に極端に近づいても、画面の外まで広がって像が消えないようにする上限。
#define MAX_BLUR_UV 0.2f

// 半径1の円盤を偏りなく埋めるサンプル位置。i番目は半径sqrt((i+0.5)/8)、角度は黄金角のi倍。
// 窓が画面を大きく占めるときの負荷を抑えるため、画素ごとに三角関数で求めず表にしておく。
static const float2 BlurTapOffsets[BLUR_TAP_COUNT] =
{
    float2(0.2500f, 0.0000f),
    float2(-0.3193f, 0.2925f),
    float2(0.0489f, -0.5569f),
    float2(0.4028f, 0.5247f),
    float2(-0.7385f, -0.1306f),
    float2(0.6996f, -0.4450f),
    float2(-0.2340f, 0.8705f),
    float2(-0.4473f, -0.8587f),
};

/**
 * @brief ガラス越しの景色を円盤状に平均し、ぼかした透過光を求める
 * @param input 描画対象の補間済み頂点情報
 * @return ぼかした背景色
 */
float3 SampleBlurredScene(PSInput input)
{
    const float2 screenUV = input.pos.xy / viewportSize;
    // 視線方向の距離で割り、カメラとの距離によらず窓の上で同じ大きさのぼけに見せる。
    const float viewDepth = max(dot(input.worldPosition - viewPosition, viewForward), 1.0f);
    // 投影行列の倍率で世界の長さをNDCへ直し、NDCの幅2をUVの幅1へ合わせるために半分にする。
    const float2 radiusUV = min(blurRadius * 0.5f * projectionScale / viewDepth, MAX_BLUR_UV);
    // 8点の間隔は半径の約0.6倍になる。同じ大きさのミップを読むと点の間が補間され、縞が出ない。
    const float mipLevel = log2(max(radiusUV.y * viewportSize.y * 0.6f, 1.0f));
    // 画素ごとに円盤を回し、同じ模様の繰り返しを磨りガラスの細かな粒へ置き換える。
    const float noise = frac(52.9829189f * frac(dot(input.pos.xy, float2(0.06711056f, 0.00583715f))));
    float sinRotation, cosRotation;
    sincos(noise * grain * TWO_PI, sinRotation, cosRotation);

    float3 sum = 0.0f;
    for (int i = 0; i < BLUR_TAP_COUNT; ++i)
    {
        const float2 tap = BlurTapOffsets[i];
        const float2 rotated = float2(tap.x * cosRotation - tap.y * sinRotation, tap.x * sinRotation + tap.y * cosRotation);
        sum += sceneColor.SampleLevel(sceneColorSampler, screenUV + rotated * radiusUV, mipLevel).rgb;
    }
    return sum / BLUR_TAP_COUNT;
}

/**
 * @brief ガラス表面の濁りを照らす光の量を求める
 * @param input 描画対象の補間済み頂点情報
 * @return アンビエントと各ライトの合計
 *
 * 表面の明るさは濁りの分しか画面に出ないので、窓のために影の比較までは行わない。
 */
float3 CalculateSurfaceLighting(PSInput input)
{
    const float3 normal = normalize(input.worldNormal);
    float3 lighting = ambientColor * ambientIntensity;

    // ModelPixelShaderと同じく、32灯分を展開せず実際の登録灯数だけを評価する。
    [loop]
    for (int i = 0; i < MAX_RENDER_LIGHTS; ++i)
    {
        if (i >= lightCount)
        {
            break;
        }

        const float3 pixelToLight = lights[i].position - input.worldPosition;
        const float distanceToLight = length(pixelToLight);
        // 影響範囲外のライトは減衰が0になるので計算を省く。
        if (lights[i].range <= 0.0f || distanceToLight >= lights[i].range)
        {
            continue;
        }

        const float3 lightDirection = pixelToLight / max(distanceToLight, 0.0001f);
        // 磨りガラスは裏からの光も散乱して明るく見えるため、Dotの絶対値で両面を同じように照らす。
        const float diffuse = abs(dot(normal, lightDirection));
        float attenuation = saturate(1.0f - distanceToLight / lights[i].range);
        attenuation *= attenuation;

        float spotFactor = 1.0f;
        if (lights[i].type == LIGHT_TYPE_SPOT)
        {
            // ライトの向きとライトからこの点への向きの余弦を、コーンの内外の範囲で減衰へ変換する。
            const float spotDot = dot(normalize(lights[i].direction), -lightDirection);
            spotFactor = smoothstep(lights[i].outerConeCos, lights[i].innerConeCos, spotDot);
        }
        lighting += lights[i].color * lights[i].intensity * diffuse * attenuation * spotFactor;
    }
    return lighting;
}

/**
 * @brief ガラス越しの景色と表面の濁りを混ぜる
 * @param input 描画対象の補間済み頂点情報
 * @return 窓の色。背景はシェーダー内で合成済みなので不透明として出力する
 */
float4 main(in PSInput input) : SV_TARGET
{
    const float3 transmitted = SampleBlurredScene(input) * tintColor;
    // 裏から強く照らされても濁りで奥の景色が隠れないよう、表面の明るさはSurface Colorを上限にする。
    const float3 surface = surfaceColor * saturate(CalculateSurfaceLighting(input));
    return float4(lerp(surface, transmitted, transparency), 1.0f);
}
