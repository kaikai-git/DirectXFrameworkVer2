#include "CommonImage.hlsli"

/**
 * @brief 速度の向きへ伸びた板ポリゴンを、芯が明るく縁と尾へ向けて消える光の線として塗る
 * @param input 乗算済みの頂点色と、幅方向をX・先端0から尾1をYとするUV
 * @return 乗算済みアルファの色。合成はONE / INV_SRC_ALPHAで、加算のパーティクルはalphaが0になる
 */
float4 main(PSInput input) : SV_TARGET
{
    // 幅の中心で1、縁で0になる値を2乗し、四角い板ポリゴンの輪郭を見せずに細い光の芯だけを残す。
    float across = 1.0 - abs(input.tex.x * 2.0 - 1.0);
    across *= across;
    // 先端ほど明るく尾へ向けて消すことで、移動してきた軌跡が冷めていくように見せる。
    float along = 1.0 - input.tex.y;
    // 色もalphaも乗算済みなので、形の濃さを両方へ同じだけ掛ける。
    // 描画先はUNORMで出力が1に丸められるため、明るさの倍率で1を超えた芯は白く飛び、高温の光らしく見える。
    return input.col * (across * along);
}
