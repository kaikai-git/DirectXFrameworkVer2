
struct PS_IN
{
    float4 pos : SV_POSITION;
    float4 col : COLOR0;
    float2 tex : TEXCOORD0;
};

Texture2D texture : register(t0);
SamplerState g_SamplerState : register(s0);

float4 main(in PS_IN input) : SV_TARGET
{
	 float4 color;
	
    // Sample関数→テクスチャから該当のUV位置のピクセル色を取って来る
    color = texture.Sample(g_SamplerState, input.tex);
    
    color *= input.col;

    return color;
}