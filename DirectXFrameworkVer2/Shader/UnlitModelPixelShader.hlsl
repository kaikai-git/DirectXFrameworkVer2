// 手に持ったアイテムに使用するピクセルシェーダー
// 暗い部屋でも手元のアイテムの形と色を見分けられるよう、ライトと影を計算せずに素材の色をそのまま出す。
#include "CommonModel.hlsli"

Texture2D mainTexture : register(t0);
SamplerState samplerState : register(s0);

/**
 * @brief 周囲のライトや影に関係なく、テクスチャと頂点カラーだけで色を決める
 * @param input 描画対象の補間済み頂点情報
 * @return ライティングを適用しない色
 */
float4 main(in PSInput input) : SV_TARGET
{
    // 手に持つ前後で明るさ以外の見た目が変わらないよう、テクスチャに頂点カラーを掛ける部分はModelPixelShaderとそろえる。
    float4 baseColor = mainTexture.Sample(samplerState, input.tex);
    baseColor *= input.col;
    return baseColor;
}
