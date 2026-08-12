// 一般的な3Dモデルに使用するピクセルシェーダー
#include "CommonModel.hlsli"

Texture2D g_texture : register(t0);
SamplerState g_SamplerState : register(s0);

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
        
        if (lights[i].type == LIGHT_TYPE_POINT)
        {
            const float3 toLight = lights[i].position - input.worldPosition; //ピクセルからライトまでのベクトルを取得
            const float distanceToLight = length(toLight);

            if (lights[i].range <= 0.0f || distanceToLight >= lights[i].range)  //影響外のライトは計算しない
            {
                continue;
            }

            const float3 lightDirection = toLight / max(distanceToLight, 0.0001f);
            const float diffuse = saturate(dot(normal, lightDirection)); //拡散反射の強さを計算 その面がどれくらいライトの方向を向いているか

        //減衰率を計算
            float attenuation = saturate(1.0f - distanceToLight / lights[i].range);
            attenuation *= attenuation; //二乗して指数的に減衰

            lighting += lights[i].color * lights[i].intensity * diffuse * attenuation;
        }
        else if (lights[i].type == LIGHT_TYPE_SPOT)
        {
            
        }

     
    }

    return float4(baseColor.rgb * lighting, baseColor.a);
}
