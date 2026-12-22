#include "CommonImage.hlsli"

Texture2D mainTexture : register(t0);
SamplerState samplerState : register(s0);


float4 main(in PSInput input) : SV_TARGET
{
	 float4 color;
	
    // Sample関数→テクスチャから該当のUV位置のピクセル色を取って来る
    color = mainTexture.Sample(samplerState, input.tex);
    color *= input.col;

    return color;
}
