#include "CommonModel.hlsli"

// RippleSurfaceのMaxRipplesと定数バッファの配置をそろえる。
#define MAX_RIPPLES 8

// RippleSurface.cppのRippleConstantsと同じ順・同じ大きさで並べる。
// 名前はCommonModel.hlsliのグローバル（cameraPositionなど）と重ならないよう、ripple・surfaceを付けて区別する。
cbuffer RippleSurfaceBuffer : register(b9)
{
    float3 rippleCameraPosition;    // 鏡面ハイライトの視線方向を求めるカメラのワールド座標
    float waveSpeed;                // 波紋の先端が広がる速さ（ワールド単位/秒）
    float3 surfaceAxisX;            // UVのU方向に対応するワールド空間の単位ベクトル
    float wavelength;               // 波1つ分の長さ（ワールド単位）
    float3 surfaceAxisZ;            // UVのV方向に対応するワールド空間の単位ベクトル
    float amplitude;                // 波の高さ
    float3 surfaceColor;            // 液面のベースカラー
    float decay;                    // 経過時間で振幅を弱める割合
    float2 surfaceSize;             // 液面の幅と奥行き（ワールド単位）
    float gloss;                    // 鏡面ハイライトの鋭さ
    float specular;                 // 鏡面ハイライトの強さ
    float lifetime;                 // 波紋の寿命（秒）
    int rippleCount;                // ripplesの先頭から何個が有効か
    float2 ripplePadding;           // ripplesを16バイト境界から始めるためのパディング
    float4 surfaceU;                // ワールド座標から液面UVのUを求める係数
    float4 surfaceV;                // ワールド座標から液面UVのVを求める係数
    float4 ripples[MAX_RIPPLES];    // xyが着水点のUV、zが着水からの経過時間（秒）。wは未使用
};

/**
 * @brief 各着水点から外へ進む波の勾配を液面上の二軸で合成する
 * @param uv 液面上のUV
 * @return 波の高さが表面の二軸に沿って変わる割合
 * @details
 * - 波の先端から3波長の区間だけを評価し、経過時間に応じて振幅を減衰させる
 * - 正弦波と包絡線の積を距離で微分し、着水点からの方向を掛けて合計する
 */
float2 CalculateRippleSlope(float2 uv)
{
    const float Pi = 3.14159265f;
    const float Tau = 2.0f * Pi;
    float2 slope = 0.0f;
    [loop]
    for (int index = 0; index < rippleCount; ++index)
    {
        const float4 ripple = ripples[index];
        // UVを面の実寸に戻すことで、縦長の血だまりでも波は円形に広がる。
        const float2 offset = (uv - ripple.xy) * surfaceSize;
        const float radius = length(offset);
        // 波の先端（着水点から waveSpeed×経過時間 の距離）を0とし、そこから内側へ何波長分離れているかを表す。
        // 0は先端、-3は先端から3波長内側の後端になる。
        const float wavePosition = (radius - waveSpeed * ripple.z) / wavelength;
        // 波は先端から3波長分の帯だけに立てる。先端より外側はまだ波が届いておらず、後端より内側は波が通り過ぎて静まった部分。
        if (wavePosition <= -3.0f || wavePosition >= 0.0f)
        {
            continue;
        }

        // 両端で高さと勾配が0になる包絡線で、波の先端と後端に継ぎ目が出るのを防ぐ。
        // windowAngleは帯の後端から先端までを0～πに対応させた角度で、sin²は両端で0、帯の中央で1になる。
        const float windowAngle = Pi * (wavePosition + 3.0f) / 3.0f;
        const float windowSin = sin(windowAngle);
        const float envelope = windowSin * windowSin;
        // 包絡線sin²(windowAngle)をwavePositionで微分した値。2sin・cos = sin(2θ)と、windowAngleの係数π/3を掛けている。
        const float envelopeSlope = (Pi / 3.0f) * sin(2.0f * windowAngle);
        const float phase = Tau * wavePosition;
        // 時間とともに指数関数的に弱め、さらに寿命の最後の25%で0へ近づける。
        // CPU側で寿命切れの波紋を配列から外したときに、波が急に消えて見えないようにするため。
        const float fade = exp(-decay * ripple.z) * (1.0f - smoothstep(lifetime * 0.75f, lifetime, ripple.z));
        // 高さ h = amplitude×fade×envelope×sin(phase) を、着水点からの距離radiusで微分した値（半径方向の傾き）。
        // wavePositionはradiusを波長で割った値なので、積の微分の結果を最後に波長で割る。
        const float radialSlope = amplitude * fade *
            (envelope * Tau * cos(phase) + envelopeSlope * sin(phase)) / wavelength;
        // 半径方向の傾きに、着水点から外へ向かう単位ベクトルを掛けて、液面の二軸の傾きに分ける。
        // 複数の波紋が重なる場所では、各波紋の傾きを足し合わせて干渉させる。
        // 中心では波面の向きが定まらないため、ゼロ除算を避けながら勾配を0へ近づける。
        slope += radialSlope * offset / max(radius, 0.001f);
    }
    return slope;
}

/**
 * @brief 暗い液面に、波紋で変化する鏡面ハイライトを描く
 * @param input モデル用頂点シェーダーから受け取った液面上の位置と法線
 * @return 液面の色
 * @details
 * - 液面上の位置を着水点と同じ座標系へ変換し、合成した波の勾配から法線を求める
 * - 既存のライト定数で直接光と鏡面ハイライトを計算する
 * - 影マップは参照しないため、液面は影の中でもライトに照らされたまま描かれる
 */
float4 main(PSInput input) : SV_TARGET
{
    // FBXのテクスチャUVに依存せず、着水判定と同じ逆変換で液面上の位置を0～1へ対応させる。
    const float4 worldPosition = float4(input.worldPosition, 1.0f);
    const float2 uv = float2(dot(worldPosition, surfaceU), dot(worldPosition, surfaceV));
    // 高さ h(x, z) の面の法線は (-∂h/∂x, 1, -∂h/∂z) に比例する。
    // 平らな液面の法線から、液面の二軸の方向へ傾きの分だけ引いて、波で傾いた法線を作る。
    // 二軸がワールド空間の単位ベクトルなので、回転した血だまりでも同じ式で求められる。
    const float2 slope = CalculateRippleSlope(uv);
    const float3 normal = normalize(normalize(input.worldNormal) - surfaceAxisX * slope.x - surfaceAxisZ * slope.y);
    const float3 towardCamera = rippleCameraPosition - input.worldPosition;
    // カメラが液面上の点に重なっても0で割らないよう、長さに下限を付けて正規化する。
    const float3 viewDirection = towardCamera / max(length(towardCamera), 0.001f);
    // Schlickの近似によるフレネル反射率。視線が液面と平行に近いほど（Dot値が0に近いほど）反射が強くなる。
    // 正面から見たときの反射率を0.25と高めにし、暗い画面でも濡れた光沢が分かるようにしている。
    const float grazing = 1.0f - saturate(dot(normal, viewDirection));
    const float reflectance = 0.25f + 0.75f * pow(grazing, 5.0f);
    // 液面の輪郭はモデルで決める。色は中心からの距離の2乗を使って外側ほど明るくし、中央を深く見せる。
    const float2 centeredUV = uv - 0.5f;
    const float radiusSquared = dot(centeredUV, centeredUV);
    const float rim = smoothstep(0.16f, 0.25f, radiusSquared);
    const float3 pigment = surfaceColor * lerp(0.46f, 0.82f, rim);
    // 環境光に0.16を足し、ライトが届かない暗い場所でも血だまりが真っ黒につぶれないようにする。
    float3 color = pigment * (0.16f + ambientColor * ambientIntensity);
    [loop]
    for (int index = 0; index < lightCount; ++index)
    {
        float3 lightDirection;
        float attenuation;
        // 照射距離の外にあるライトは、この点を照らさないため計算を省く。
        if (!TryCalculateLightFalloff(index, input.worldPosition, lightDirection, attenuation))
        {
            continue;
        }
        if (lights[index].type == LIGHT_TYPE_SPOT)
        {
            attenuation *= CalculateSpotFactor(index, lightDirection);
        }

        // 波紋で傾いた法線から正反射方向を求め、カメラに反射光が届く角度だけ光沢を加える。
        // 拡散光はLambertの式で、法線とライト方向のDot値（入射角の余弦）を明るさにする。裏側からの光は0にする。
        const float diffuse = saturate(dot(normal, lightDirection));
        const float3 reflectedLight = reflect(-lightDirection, normal);
        // 鏡面光はPhongの式で、正反射方向と視線方向のDot値をglossで累乗し、正反射に近い狭い範囲だけを光らせる。
        // 波で法線が揺れると正反射方向も揺れるため、ハイライトが波紋に沿って動く。
        const float shine = pow(saturate(dot(reflectedLight, viewDirection)), gloss) * reflectance * specular;
        color += attenuation * lights[index].color * lights[index].intensity * (diffuse * pigment + shine);
    }
    return float4(color, 1.0f);
}
