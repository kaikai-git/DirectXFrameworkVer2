#pragma once
#include <SimpleMath.h>
#include <array>        // std::array
#include <string_view>  // std::string_view
#include <cstdint>      // std::int32_t

constexpr int MAX_RENDER_LIGHTS = 4;

enum class LightType : std::int32_t //int32_t : 4バイト列挙型の基底型を32bit符号付き整数に固定する
{
    POINT_LIGHT,
    SPOT_LIGHT,
    NUM_TYPES
};


//ライト一つ当たりのデータ
struct alignas(16) LightData
{

    //16バイト
    DirectX::SimpleMath::Vector3 position{};
    float range = 40.0f;

    //16バイト
    DirectX::SimpleMath::Vector3 color{ 1.0f, 1.0f, 1.0f };
    float intensity = 1.0f;

    //16バイト
    DirectX::SimpleMath::Vector3 direction{0.0f, 0.0f, -1.0f};
    LightType type = LightType::POINT_LIGHT;


    //16バイト
    float innerConeCos = 0.9f;
    float outerConeCos = 0.8f;
    float padding[2]{};
};
static_assert(sizeof(LightData) == 64);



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

inline constexpr std::array<std::string_view, 2>
LightTypeNames{"Point","Spot"};
