#include "CommonModel.hlsli"
#include "Outline.hlsli"

float4 main(VS_IN input) : SV_POSITION
{
    // モデル空間で頂点を押し出し、既存のワールド・ビュー・射影行列はそのまま使用する。
    float normalLength = length(input.nrm);
    float3 normal = input.nrm / max(normalLength, 0.000001f);
    float4 position = float4(input.pos.xyz + normal * outlineWidth, 1.0f);
    return mul(mul(mul(position, world), view), projection);
}
