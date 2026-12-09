#include "CommonImage.hlsli"

/**
 * @brief ビルボードを、中心ほど濃く縁で消える丸として塗る
 * @param input 乗算済みの頂点色と、中心を(0.5, 0.5)とするUV
 * @return 乗算済みアルファの色。合成はONE / INV_SRC_ALPHAで、加算のパーティクルはalphaが0になる
 */
float4 main(PSInput input) : SV_TARGET
{
    // 板ポリゴンの中心からの距離を、縁の中点で1になるよう測る。四隅は1を超えるため、丸の外として塗らない。
    float distanceFromCenter = length(input.tex * 2.0 - 1.0);
    // 直線的に消すと縁がくっきり見えるため2乗し、中心の明るさを保ったまま縁へ向けて柔らかく消す。
    float strength = saturate(1.0 - distanceFromCenter);
    strength *= strength;
    return input.col * strength;
}
