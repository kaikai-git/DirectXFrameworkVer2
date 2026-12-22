#ifndef VISION_BLUR_HLSLI
#define VISION_BLUR_HLSLI

struct VisionBlurSettings
{
    float strength;
    float maxRadiusPixels;
    float2 padding;
};

// 周囲の参照点の数。演出中だけ実行されるため、輪郭が段にならない程度の数を使う。
#define VISION_BLUR_SAMPLE_COUNT 24

// ぼかし半径を指定するときの基準の画面の高さ。ウィンドウの希望サイズ1920x1080に合わせる。
#define VISION_BLUR_REFERENCE_HEIGHT 1080.0f

// 黄金角で参照点を回すと、同心円状に並べるより少ない点数で円盤全体を偏りなく埋められる。
static const float VisionBlurGoldenAngle = 2.39996323f;

/**
 * @brief 画面上の位置に応じて、実際に周囲を参照する半径を求める
 * @param uv 画面テクスチャのUV座標
 * @param strength 0～1のぼかしの強さ
 * @param maxRadiusPixels 強さ1のときに画面端で参照する半径（1080p換算のピクセル）
 * @return このピクセルで使うぼかし半径（1080p換算のピクセル）
 */
float CalculateVisionBlurRadius(float2 uv, float strength, float maxRadiusPixels)
{
    // 中央を0、四隅を1とする距離にし、画面比率に関係なく端ほど強くぼかす。
    const float distanceFromCenter = saturate(length(uv * 2.0f - 1.0f) * 0.70710678f);
    const float edge = smoothstep(0.0f, 1.0f, distanceFromCenter);

    // 中央だけ強さの2乗を使い、強さが下がるほど中央が先にクリアになるようにする。
    // 強さ1と0では端と中央が一致するため、演出の開始時と終了時に見た目の段差が出ない。
    const float localStrength = lerp(strength * strength, strength, edge);
    return maxRadiusPixels * localStrength;
}

/**
 * @brief ピクセルごとに参照点の並びを回す角度を求める
 * @param pixelPosition 画面上のピクセル座標
 * @return 0～2πの回転角
 */
float CalculateVisionBlurRotation(float2 pixelPosition)
{
    // 全ピクセルで同じ並びを使うと、強いぼかしで元の像が数枚ずれて重なったように見える。
    // 隣のピクセルと並びをずらしてそのずれを細かいパーティクルに分散させ、VHSのノイズになじませる。
    const float noise = frac(52.9829189f * frac(dot(pixelPosition, float2(0.06711056f, 0.00583715f))));
    return noise * 6.2831853f;
}

/**
 * @brief 単位円盤上の参照位置を求める
 * @param index 参照点の番号
 * @param rotation ピクセルごとの回転角
 * @return 半径1の円盤内の位置
 */
float2 CalculateVisionBlurOffset(int index, float rotation)
{
    // 番号の平方根を半径にすると、円盤の面積に対して参照点が均等に分布する。
    const float radius = sqrt((index + 0.5f) / VISION_BLUR_SAMPLE_COUNT);
    const float angle = index * VisionBlurGoldenAngle + rotation;
    return float2(cos(angle), sin(angle)) * radius;
}

/**
 * @brief 参照点の重みを求める
 * @param index 参照点の番号
 * @return 中心ほど大きくなる重み
 */
float CalculateVisionBlurWeight(int index)
{
    // 円盤内で一様に平均すると輪郭が箱型のぼけになるため、
    // 中心からの距離の2乗に応じて重みを下げ、ガウスぼかしに近い柔らかいにじみにする。
    const float squaredRadius = (index + 0.5f) / VISION_BLUR_SAMPLE_COUNT;
    return exp(-2.0f * squaredRadius);
}

#endif
