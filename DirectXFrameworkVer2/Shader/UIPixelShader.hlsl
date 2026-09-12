#include "CommonUI.hlsli"
Texture2D g_texture : register(t0);
SamplerState g_SamplerState : register(s0);

float4 main(PS_IN input) : SV_TARGET
{
    
    float4 color;
	
    // Sample関数→テクスチャから該当のUV位置のピクセル色を取って来る
    color = g_texture.Sample(g_SamplerState, input.uv);
    color *= input.color;

    return color;
   
}
