#include "CommonImage.hlsli"

Texture2D mainTexture : register(t0);
SamplerState samplerState : register(s0);

/**
 * @brief 板ポリゴンへスプライトの画像を貼り、頂点色で色と不透明度を付ける
 * @param input 乗算済みの頂点色とUV
 * @return 乗算済みアルファの色。合成はONE / INV_SRC_ALPHAで、加算のパーティクルはalphaが0になる
 */
float4 main(PSInput input) : SV_TARGET
{
    float4 sampled = mainTexture.Sample(samplerState, input.tex);
    // 画像は透過を色へ掛けていない形式で保存されているため、ここで掛けて頂点色と同じ乗算済みの形にそろえる。
    return float4(sampled.rgb * sampled.a * input.col.rgb, sampled.a * input.col.a);
}
