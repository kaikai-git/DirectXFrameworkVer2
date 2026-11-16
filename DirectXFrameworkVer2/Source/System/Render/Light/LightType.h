#pragma once
#include <SimpleMath.h>
#include <array>        // std::array
#include <string_view>  // std::string_view
#include <cstdint>      // std::int32_t
#include <cstddef>

constexpr int MaxRenderLights = 32;

enum class LightType : std::int32_t //int32_t : 4バイト列挙型の基底型を32bit符号付き整数に固定する
{
    PointLight,
    SpotLight,
    NumTypes
};

// Inspectorの選択肢に表示するLightTypeの名前。LightTypeの並び順と一致させる。
inline constexpr const char* LightTypeNames[] =
{
    "Point",
    "Spot"
};

// 種類を追加して名前を書き忘れると、Inspectorの選択肢と値がずれるため、要素数をそろえる。
static_assert(
    (sizeof(LightTypeNames) / sizeof(LightTypeNames[0])) ==
    static_cast<std::size_t>(LightType::NumTypes));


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
    LightType type = LightType::PointLight;


    //16バイト
    float innerConeCos = 0.9f;
    float outerConeCos = 0.8f;
    // 描画用コピーだけに影の配列番号を割り当て、Componentの保存データとは分離する。
    std::int32_t shadowIndex = -1;
    float padding = 0.0f;
};
static_assert(sizeof(LightData) == 64);
static_assert(offsetof(LightData, shadowIndex) == 56);
static_assert(offsetof(LightData, type) == 44);



//定数バッファに送るライトのデータ
struct alignas(16) LightConstantBuffer
{
    LightData lights[MaxRenderLights]{};

    DirectX::SimpleMath::Vector3 cameraPosition{};
    int lightCount = 0;


    //アンビエントライトの設定
    DirectX::SimpleMath::Vector3 ambientColor{
        0.05f, 0.05f, 0.07f
    };
    float ambientIntensity = 1.0f;
};

static_assert(sizeof(LightConstantBuffer) % 16 == 0);
static_assert(sizeof(LightConstantBuffer) == 2080);
static_assert(offsetof(LightConstantBuffer, cameraPosition) == 2048);
static_assert(offsetof(LightConstantBuffer, lightCount) == 2060);
static_assert(offsetof(LightConstantBuffer, ambientColor) == 2064);
