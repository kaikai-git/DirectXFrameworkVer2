#ifndef COLOR_GRADING_HLSLI
#define COLOR_GRADING_HLSLI

struct ColorGradingSettings
{
    uint gColorGradingEnabled;
    float gExposure;
    float gContrast;
    float gSaturation;
    float gGamma;
    float3 gTint;
};

/**
 * @brief シーン色へカラーグレーディングを適用する
 * @param color 入力されたシーン色
 * @param exposure 露光量。2のべき乗で明るさを調整する
 * @param contrast コントラスト。中間値を基準に明暗の差を調整する
 * @param saturation 彩度。0で輝度成分だけのモノクロになる
 * @param gamma ガンマ補正値
 * @param tint RGBごとの色味補正値
 * @return 補正後のシーン色
 */
float3 ApplyColorGrading(
    float3 color,
    float exposure,
    float contrast,
    float saturation,
    float gamma,
    float3 tint)
{
    // 露光量は2のべき乗で扱うと、1段分の増減を直感的に調整できる。
    color *= exp2(exposure);

    // 0.5を中間値として明暗差だけを拡大・縮小する。
    color = (color - 0.5f) * contrast + 0.5f;

    // 人の明るさの感じ方に近い輝度を残し、彩度だけを補間する。
    const float luminance = dot(color, float3(0.2126f, 0.7152f, 0.0722f));
    color = lerp(luminance.xxx, color, saturation);

    // 暗部で負数をpowへ渡さないようにしてから、表示用のガンマへ変換する。
    color = pow(max(color, 0.0f), 1.0f / max(gamma, 0.0001f));

    // Tintは最後に乗算し、RGBごとの色味を独立して調整できるようにする。
    return color * tint;
}

#endif
