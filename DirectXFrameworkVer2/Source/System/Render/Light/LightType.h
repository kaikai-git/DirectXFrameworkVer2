#pragma once
#include <SimpleMath.h>

constexpr int MAX_RENDER_LIGHTS = 4;

//ライト一つ当たりのデータ
struct alignas(16) LightData
{
    DirectX::SimpleMath::Vector3 position{};
    float range = 40.0f;

    DirectX::SimpleMath::Vector3 color{ 1.0f, 1.0f, 1.0f };
    float intensity = 1.0f;
};
static_assert(sizeof(LightData) == 32);



//定数バッファに送るライトのデータ
struct alignas(16) LightConstantBuffer
{
    LightData lights[MAX_RENDER_LIGHTS]{};

    DirectX::SimpleMath::Vector3 cameraPosition{};
    int lightCount = 0;


    //アンビエントライトの設定
    DirectX::SimpleMath::Vector3 ambientColor{
        0.05f, 0.05f, 0.07f
    };
    float ambientIntensity = 1.0f;
};

static_assert(sizeof(LightConstantBuffer) % 16 == 0);
