#include "CommonModel.hlsli"
#include "Outline.hlsli"

float4 main(VSInput input) : SV_POSITION
{
    // モデル空間で頂点を押し出し、既存のワールド・ビュー・射影行列はそのまま使用する。
    float normalLength = length(input.nrm);
    float3 normal = input.nrm / max(normalLength, 0.000001f);   //法線を正規化　0ベクトル対策で小さい数で割る
    float4 position = float4(input.pos.xyz + normal * outlineWidth, 1.0f);  //頂点を法線方向に押し出す
    return mul(mul(mul(position, world), view), projection);
}
