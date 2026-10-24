// 一般的な3Dモデルに使用するピクセルシェーダー
#include "CommonModel.hlsli"

Texture2D g_texture : register(t0);
Texture2DArray<float> g_shadowMap : register(t1);
TextureCubeArray<float> g_pointShadowMap : register(t2);
SamplerState g_SamplerState : register(s0);
SamplerComparisonState g_shadowSampler : register(s1);


cbuffer shadowLightConstants : register(b6)
{
    float4x4 gSpotViewProjection[10];
    // x/yは深度式の係数、z/wはnear/far。C++のShadowSceneConstantsと同じ配置にする。
    float4 gPointDepthParams[10];

    float gShadowStrength;
    int gShadowEnabled;
    float2 gShadowPadding;
}

/**
 * @brief スポットの投影範囲内だけ深度を比較し、範囲外は未遮蔽として扱う
 * @param worldPosition 受光点のワールド座標
 * @param slice スポット影の配列番号
 * @return 影の強さを反映したライトの可視率
 */
float CalculateSpotShadowVisibility(float3 worldPosition, int slice)
{
    // ワールド座標をライト視点のクリップ空間へ変換し、記録時と同じ深度を求める。
    const float4 lightClipPosition = mul(float4(worldPosition, 1.0f), gSpotViewProjection[slice]);
    float visibility = 1.0f;
    // ライトの背後や投影中心付近では透視除算できないため、影の参照を省略する。
    if (lightClipPosition.w > 0.0001f)
    {
        const float3 lightNdc = lightClipPosition.xyz / lightClipPosition.w;
        // NDCの上向きYをテクスチャの下向きYへ変換する。
        const float2 shadowUV = float2(lightNdc.x * 0.5f + 0.5f, 0.5f - lightNdc.y * 0.5f);
        // 記録されていない投影範囲を遮蔽扱いにせず、直接光を維持する。
        if (all(shadowUV >= 0.0f) && all(shadowUV <= 1.0f) && lightNdc.z >= 0.0f && lightNdc.z <= 1.0f)
        {
            visibility = g_shadowMap.SampleCmpLevelZero(g_shadowSampler, float3(shadowUV, slice), lightNdc.z);
        }
    }
    // 強さ0では直接光を維持し、1では深度比較結果をそのまま使う。
    return lerp(1.0f, visibility, saturate(gShadowStrength));
}

/**
 * @brief キューブ面の投影深度を復元し、ポイントライトの遮蔽率を取得する
 * @param worldPosition 受光点のワールド座標
 * @param lightPosition 光源のワールド座標
 * @param cube ポイント影のキューブ番号
 * @return 影の強さを反映したライトの可視率
 */
float CalculatePointShadowVisibility(float3 worldPosition, float3 lightPosition, int cube)
{
    const float3 lightToPixel = worldPosition - lightPosition;
    // キューブは最大絶対成分の軸の面を選ぶ。その面の視点深度はユークリッド距離ではなく、この最大成分になる。
    const float z = max(abs(lightToPixel.x), max(abs(lightToPixel.y), abs(lightToPixel.z)));
    const float4 params = gPointDepthParams[cube];
    float visibility = 1.0f;
    // near未満は未記録のため未遮蔽とし、光源上でのゼロ除算も防ぐ。
    if (z >= params.z && z <= params.w && z > 0.0001f)
    {
        // 記録時と同じ左手系透視投影へ変換し、非線形深度同士を比較する。
        const float depth = params.x + params.y / z;
        visibility = g_pointShadowMap.SampleCmpLevelZero(g_shadowSampler, float4(lightToPixel, cube), depth);
    }
    return lerp(1.0f, visibility, saturate(gShadowStrength));
}

/**
 * @brief 各ライトの直接光だけに対応する影を適用する
 * @param input 描画対象の補間済み頂点情報
 * @return 照明を反映した色
 */
float4 main(in PS_IN input) : SV_TARGET
{
    // テクスチャからUV位置のピクセル色を取得する。
    float4 baseColor = g_texture.Sample(g_SamplerState, input.tex);
    baseColor *= input.col;

    //アンビエントライト適応
    const float3 normal = normalize(input.worldNormal);
    float3 lighting = ambientColor * ambientIntensity;

    // 32灯分を展開してシェーダーを肥大化させず、実際の登録灯数だけを評価する。
    [loop]
    for (int i = 0; i < MAX_RENDER_LIGHTS; ++i)
    {
        if (i >= lightCount)
        {
            break;
        }
        
        //ポイントライトの処理
        if (lights[i].type == LIGHT_TYPE_POINT)
        {
            const float3 pixelToLight = lights[i].position - input.worldPosition; //ピクセルからライトまでのベクトルを取得
            const float distanceToLight = length(pixelToLight);

            if (lights[i].range <= 0.0f || distanceToLight >= lights[i].range)  //影響外のライトは計算しない
            {
                continue;
            }

            const float3 lightDirection = pixelToLight / max(distanceToLight, 0.0001f);
            const float diffuse = saturate(dot(normal, lightDirection)); //拡散反射の強さを計算 その面がどれくらいライトの方向を向いているか

            //減衰率を計算
            float attenuation = saturate(1.0f - distanceToLight / lights[i].range);
            attenuation *= attenuation; //二乗して指数的に減衰

            float visibility = 1.0f;
            if (gShadowEnabled != 0 && lights[i].shadowIndex >= 0 && lights[i].shadowIndex < 10)
            {
                visibility = CalculatePointShadowVisibility(input.worldPosition, lights[i].position, lights[i].shadowIndex);
            }
            lighting += lights[i].color * lights[i].intensity * diffuse * attenuation * visibility;
        }
        //スポットライトの処理
        else if (lights[i].type == LIGHT_TYPE_SPOT)
        {
            const float3 pixelToLight = lights[i].position - input.worldPosition; //ピクセルからライトまでのベクトルを取得
            const float distanceToLight = length(pixelToLight);

            if (lights[i].range <= 0.0f || distanceToLight >= lights[i].range)  //影響外のライトは計算しない
            {
                continue;
            }

            const float3 lightDirection = pixelToLight / max(distanceToLight, 0.0001f); //正規化
            const float diffuse = saturate(dot(normal, lightDirection)); //拡散反射の強さを計算 その面がどれくらいライトの方向を向いているか

            //減衰率を計算
            float attenuation = saturate(1.0f - distanceToLight / lights[i].range);
            attenuation *= attenuation; //二乗して指数的に減衰
            
            // ライトからピクセルへ向かう方向
            const float3 lightToPixelDirection = -lightDirection;

            const float spotDot = dot(normalize(lights[i].direction),lightToPixelDirection);

            const float spotFactor =smoothstep( lights[i].outerConeCos, lights[i].innerConeCos,spotDot);    //スポットライトの内側と外側を滑らかに減衰させる

            // 基本は影なし。
            float visibility = 1.0f;

            // ShadowMapを生成したSpot Lightにだけ影を適用する。
            if (gShadowEnabled != 0 && lights[i].shadowIndex >= 0 && lights[i].shadowIndex < 10)
            {
                visibility = CalculateSpotShadowVisibility(input.worldPosition, lights[i].shadowIndex);
            }
            lighting += lights[i].color * lights[i].intensity * diffuse * attenuation * spotFactor * visibility;
        }
    }

    return float4(baseColor.rgb * lighting, baseColor.a);
}
