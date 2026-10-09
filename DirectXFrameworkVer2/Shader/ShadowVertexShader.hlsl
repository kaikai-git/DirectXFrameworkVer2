cbuffer ShadowObjectBuffer : register(b0)
{
    float4x4 gWorld;
};

cbuffer ShadowLightBuffer : register(b1)
{
    float4x4 gLightViewProjection;
};

struct VS_IN
{
    float3 position : POSITION;
};

float4 main(VS_IN input) : SV_POSITION
{
    // ShadowMapへ書き込む深度を、まずワールド空間の位置へ変換する。
    const float4 worldPosition = mul(float4(input.position, 1.0f), gWorld);

    // ライト視点のクリップ空間へ移し、深度バッファへ比較可能な座標を出力する。
    return mul(worldPosition, gLightViewProjection);
}
