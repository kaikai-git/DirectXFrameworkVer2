//一般的なモデルに使用する頂点シェーダー

#include "CommonModel.hlsli"

PSInput main(in VSInput input)
{
    PSInput output;
    
    const float4 worldPosition = mul(input.pos, world);
    output.pos = mul(worldPosition, view);
    output.pos = mul(output.pos, projection);
    output.worldPosition = worldPosition.xyz;
    output.worldNormal = normalize(mul(input.nrm, (float3x3)world));
    
    output.col = input.col;
    output.tex = input.tex;
    return output;
}
