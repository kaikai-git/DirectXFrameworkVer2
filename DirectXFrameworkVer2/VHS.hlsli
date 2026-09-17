#ifndef VHS_HLSLI
#define VHS_HLSLI

struct VHSSettings
{
    uint gVHSEnabled;
    float gDistortion;
    float gChromaticOffset;
    float gNoiseIntensity;
    float gScanlineIntensity;
    float gScanlineFrequency;
    float gTime;
    float gPadding;
};

/**
 * @brief 画面の走査行ごとに揺らぎを加え、VHS風の水平ずれを作る
 * @param uv 画面テクスチャのUV座標
 * @param distortion 水平方向の最大ずれ幅
 * @param time エフェクト開始からの経過時間
 * @return 水平ずれを反映したUV座標
 */
float2 ApplyVHSDistortion(float2 uv, float distortion, float time)
{
    const float frame = floor(time * 12.0f);
    const float row = floor(uv.y * 240.0f);

    // 行番号とフレームを種にして行ごとの揺らぎを作り、フレーム単位で更新する。
    const float rowNoise = frac(sin(dot(float2(row, frame), float2(127.1f, 311.7f))) * 43758.5453f) * 2.0f - 1.0f;
    const float wave = sin(uv.y * 78.0f + time * 8.0f);

    // まれに現れる横帯を加えることで、一定周期の波形だけでは出ないテープの乱れを表現する。
    const float glitchChance = step(0.985f, frac(sin(frame * 19.19f) * 43758.5453f));
    const float bandPosition = frac(uv.y - time * 0.13f);
    const float trackingBand = glitchChance * (1.0f - smoothstep(0.0f, 0.025f, abs(bandPosition - 0.5f)));
    const float displacement = rowNoise * 0.45f + wave * 0.35f + trackingBand * 1.5f;

    uv.x += displacement * distortion;
    return saturate(uv);
}

/**
 * @brief 走査線と時間変化するアナログノイズを映像へ重ねる
 * @param color 入力映像のRGB色
 * @param uv 画面テクスチャのUV座標
 * @param noiseIntensity ノイズの強さ
 * @param scanlineIntensity 走査線による明度低下の強さ
 * @param scanlineFrequency 画面縦方向に表示する走査線の本数
 * @param time エフェクト開始からの経過時間
 * @return VHS効果を加えたRGB色
 */
float3 ApplyVHS(
    float3 color,
    float2 uv,
    float noiseIntensity,
    float scanlineIntensity,
    float scanlineFrequency,
    float time)
{
    // UV上の周期を縦方向へ並べ、波の谷だけを暗くして水平走査線を表現する。
    const float scanlineWave = 0.5f + 0.5f * sin(uv.y * scanlineFrequency * 6.2831853f + time * 18.0f);
    color *= 1.0f - scanlineWave * scanlineIntensity;

    // ピクセル位置と時間フレームを乱数の種にし、静止画ではなく時間とともに変わる粒状ノイズにする。
    const float2 pixelPosition = floor(uv * float2(1920.0f, 1080.0f));
    const float frame = floor(time * 24.0f);
    const float noise = frac(sin(dot(pixelPosition + float2(frame * 17.0f, frame * 31.0f), float2(12.9898f, 78.233f))) * 43758.5453f) - 0.5f;

    return color + noise * noiseIntensity;
}

#endif
