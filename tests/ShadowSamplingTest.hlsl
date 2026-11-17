// 実際のモデル用影関数を呼び、テスト側へ深度比較の実装を複製しない。
#define main ModelPixelMain
#include "../DirectXFrameworkVer2/Shader/ModelPixelShader.hlsl"
#undef main

RWStructuredBuffer<float2> results : register(u0);

/**
 * @brief 全70面の遮蔽物手前と奥を評価する
 * @param id 検証する面の番号
 */
[numthreads(70, 1, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
    if (id.x < 10)
    {
        results[id.x] = float2(CalculateSpotShadowVisibility(float3(0, 0, -10), id.x),
            CalculateSpotShadowVisibility(float3(0, 0, -1), id.x));
    }
    else
    {
        const float3 directions[6] = {
            float3(1,0,0), float3(-1,0,0), float3(0,1,0),
            float3(0,-1,0), float3(0,0,1), float3(0,0,-1)};
        const uint cube = (id.x - 10) / 6;
        const float3 direction = directions[(id.x - 10) % 6];
        results[id.x] = float2(CalculatePointShadowVisibility(direction * 10, float3(0,0,0), cube),
            CalculatePointShadowVisibility(direction, float3(0,0,0), cube));
    }
}
