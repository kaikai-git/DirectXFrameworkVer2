#define LIGHT_TYPE_POINT 0
#define LIGHT_TYPE_SPOT  1

//一般的なモデル用の共通データ

cbuffer WorldBuffer : register(b0)
{
    matrix world;
}

cbuffer ViewBuffer : register(b1)
{
    matrix view;
}

cbuffer ProjectionBuffer : register(b2)
{
    matrix projection;
}


#define MAX_RENDER_LIGHTS 32

struct LightData
{
    float3 position;
    float range;

    float3 color;
    float intensity;
    
    float3 direction;
    int type;

    float innerConeCos;
    float outerConeCos;
    int shadowIndex;
    float padding;
};

cbuffer LightBuffer : register(b3)
{
    LightData lights[MAX_RENDER_LIGHTS];

    float3 cameraPosition;
    int lightCount;
    
    float3 ambientColor;
    float ambientIntensity;
};


struct VSInput
{
    float4 pos : POSITION0;
    float3 nrm : NORMAL0;
    float4 col : COLOR0;
    float2 tex : TEXCOORD0;
};

struct PSInput
{
    float4 pos : SV_POSITION;
    float3 worldPosition : TEXCOORD1;
    float3 worldNormal : TEXCOORD2;
    float4 col : COLOR0;
    float2 tex : TEXCOORD0;
};
