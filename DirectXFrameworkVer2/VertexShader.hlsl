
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

struct VS_IN
{
    float4 pos : POSITION0;
    //float4 nrm : NORMAL0;
    float4 col : COLOR0;
    float2 tex : TEXCOORD0;
};

struct PS_IN
{
    float4 pos : SV_POSITION;
    float4 col : COLOR0;
    float2 tex : TEXCOORD0;
};

PS_IN main(in VS_IN input)
{
    PS_IN output;
    
    matrix wvp;
    wvp = mul(world, view);
    wvp = mul(wvp, projection);
    output.pos = mul(input.pos, wvp);
    
    
    output.col = input.col;
    output.tex = input.tex;
    return output;
}