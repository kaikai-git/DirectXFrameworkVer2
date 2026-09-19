// 一般的な3Dモデルに使用するピクセルシェーダー
#include "CommonModel.hlsli"

Texture2D g_texture : register(t0);
Texture2D g_shadowMap : register(t1);
SamplerState g_SamplerState : register(s0);
SamplerComparisonState g_shadowSampler : register(s1);


cbuffer shadowLightConstants : register(b6)
{
    float4x4 gShadowLightViewProjection;

    float gShadowStrength;
    int gShadowLightIndex;
    int gShadowEnabled;
    float gShadowPadding;
}

/**
 * @brief ワールド座標からShadowMapを参照し、ライトの可視率を求める
 * @param worldPosition 影を判定するピクセルのワールド座標
 * @return 1.0ならライトから見えている、0.0なら遮蔽されている
 */
float CalculateShadowVisibility(float3 worldPosition)
{
    // ピクセル位置をライト視点のクリップ空間へ変換する
    const float4 lightClipPosition = mul(float4(worldPosition, 1.0f), gShadowLightViewProjection);
    
    //ライトから見て背後にある場合はShadowMapを参照しない
    if(lightClipPosition.w <= 0.0001f)
    {
        return 1.0f;
    }
    
    //透視除算してNDC座標に変換する
    const float3 lightNdc = lightClipPosition.xyz / lightClipPosition.w;
    
    //DirectXのNDC座標からShadowMapのUV座標へ変換する
    const float2 shadowUV = float2(lightNdc.x * 0.5f + 0.5f,0.5f - lightNdc.y * 0.5f);
    
    
       // ShadowMapの範囲外なら影を適用しない。
    if (shadowUV.x < 0.0f ||
        shadowUV.x > 1.0f ||
        shadowUV.y < 0.0f ||
        shadowUV.y > 1.0f ||
        lightNdc.z < 0.0f ||
        lightNdc.z > 1.0f)
    {
        return 1.0f;
    }
    
       // ShadowMapに保存された深度と、
    // 現在のピクセルのライトからの深度を比較する。
    const float comparisonResult =
    //SampleCmpLevelZero( 比較用Sampler, 参照するUV,比較したい深度);
        g_shadowMap.SampleCmpLevelZero(g_shadowSampler,shadowUV, lightNdc.z);
    
      // shadowStrength = 0なら影なし、
    // 1ならShadowMapの比較結果をそのまま使用する。
    return lerp(1.0f,comparisonResult, saturate(gShadowStrength));
}


    float4 main(in PS_IN input) : SV_TARGET
{
    // テクスチャからUV位置のピクセル色を取得する。
    float4 baseColor = g_texture.Sample(g_SamplerState, input.tex);
    baseColor *= input.col;

    //アンビエントライト適応
    const float3 normal = normalize(input.worldNormal);
    float3 lighting = ambientColor * ambientIntensity;

    [unroll]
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

            lighting += lights[i].color * lights[i].intensity * diffuse * attenuation;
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
            if (gShadowEnabled != 0 &&i == gShadowLightIndex)
            {
                visibility = CalculateShadowVisibility(input.worldPosition);
            }
            lighting += lights[i].color * lights[i].intensity * diffuse * attenuation * spotFactor * visibility;
        }
    }

    return float4(baseColor.rgb * lighting, baseColor.a);
}
