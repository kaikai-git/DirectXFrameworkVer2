#define LIGHT_TYPE_POINT 0
#define LIGHT_TYPE_SPOT  1

//一般的なモデル用の共通データ

#include "CommonTransform.hlsli"

#define MAX_RENDER_LIGHTS 32

struct LightData
{
    float3 position;
    float range;

    float3 color;
    float intensity;
    
    float3 direction;
    int type;

    float innerConeCos;
    float outerConeCos;
    int shadowIndex;
    float padding;
};

cbuffer LightBuffer : register(b3)
{
    LightData lights[MAX_RENDER_LIGHTS];

    float3 cameraPosition;
    int lightCount;
    
    float3 ambientColor;
    float ambientIntensity;
};


struct VSInput
{
    float4 pos : POSITION0;
    float3 nrm : NORMAL0;
    float4 col : COLOR0;
    float2 tex : TEXCOORD0;
};

struct PSInput
{
    float4 pos : SV_POSITION;
    float3 worldPosition : TEXCOORD1;
    float3 worldNormal : TEXCOORD2;
    float4 col : COLOR0;
    float2 tex : TEXCOORD0;
};

/**
 * @brief 受光点から見たライトの方向と、距離による減衰を求める
 * @param lightIndex 評価するライトの番号
 * @param worldPosition 受光点のワールド座標
 * @param lightDirection 受光点からライトへ向かう単位ベクトルの出力先
 * @param attenuation 距離による減衰の出力先
 * @return ライトの影響範囲内ならtrue。範囲外なら減衰が0になるので呼び出し側で計算を省ける
 */
bool TryCalculateLightFalloff(int lightIndex, float3 worldPosition, out float3 lightDirection, out float attenuation)
{
    const float3 pixelToLight = lights[lightIndex].position - worldPosition; //ピクセルからライトまでのベクトルを取得
    const float distanceToLight = length(pixelToLight);
    const float lightRange = lights[lightIndex].range;

    // ライトと同じ位置でゼロ除算しないよう、距離に下限を設けて単位ベクトルへそろえる。
    lightDirection = pixelToLight / max(distanceToLight, 0.0001f);
    attenuation = 0.0f;

    if (lightRange <= 0.0f || distanceToLight >= lightRange)  //影響外のライトは計算しない
    {
        return false;
    }

    //減衰率を計算
    attenuation = saturate(1.0f - distanceToLight / lightRange);
    attenuation *= attenuation; //二乗して指数的に減衰
    return true;
}

/**
 * @brief スポットライトのコーン内外の減衰を求める
 * @param lightIndex 評価するスポットライトの番号
 * @param lightDirection 受光点からライトへ向かう単位ベクトル
 * @return コーンの内側で1、外側で0になる減衰
 */
float CalculateSpotFactor(int lightIndex, float3 lightDirection)
{
    // ライトの向きとライトからこの点への向きの余弦を、コーンの内外の範囲で減衰へ変換する。
    const float spotDot = dot(normalize(lights[lightIndex].direction), -lightDirection);
    return smoothstep(lights[lightIndex].outerConeCos, lights[lightIndex].innerConeCos, spotDot);    //スポットライトの内側と外側を滑らかに減衰させる
}
