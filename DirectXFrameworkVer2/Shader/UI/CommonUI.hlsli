//UI用のデータ

cbuffer UIScreenBuffer : register(b0)
{
    float2 screenSize;
    float2 padding;
};

struct VS_IN
{
    float3 position : POSITION0;
    float4 color : COLOR0;
    float2 uv : TEXCOORD0;
};

struct PS_IN
{
    float4 position : SV_POSITION;
    float4 color : COLOR0;
    float2 uv : TEXCOORD0;
};
