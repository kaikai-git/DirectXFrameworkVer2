//一般的な画像用の共通データ

#include "CommonTransform.hlsli"

struct VSInput
{
    float4 pos : POSITION0;
    //float4 nrm : NORMAL0;
    float4 col : COLOR0;
    float2 tex : TEXCOORD0;
};

struct PSInput
{
    float4 pos : SV_POSITION;
    float4 col : COLOR0;
    float2 tex : TEXCOORD0;
};
