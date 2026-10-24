#pragma once

#include <SimpleMath.h>
#include <cstdint>
#include <cstddef>
#include <DirectXCollision.h>

inline constexpr int MAX_SPOT_SHADOWS = 10;
inline constexpr int MAX_POINT_SHADOWS = 10;
inline constexpr int POINT_SHADOW_FACES = 6;

namespace ShadowBinding
{
	inline constexpr std::uint32_t ObjectConstantBufferSlot = 0;
	inline constexpr std::uint32_t LightConstantBufferSlot = 1;
	inline constexpr std::uint32_t SceneLightConstantBufferSlot = 6;
	inline constexpr std::uint32_t ShadowMapTextureSlot = 1;
	inline constexpr std::uint32_t PointShadowMapTextureSlot = 2;
	inline constexpr std::uint32_t ShadowSamplerSlot = 1;
}

struct ShadowObjectConstants
{
	DirectX::SimpleMath::Matrix world{};
};

// CPU上の行列と視錐台を同じPassに保持し、描画とカリングの座標系を一致させる。
struct ShadowPassData
{
	DirectX::SimpleMath::Matrix lightViewProjection{};
	DirectX::BoundingFrustum worldFrustum{};
};

struct PointShadowData
{
	ShadowPassData faces[POINT_SHADOW_FACES]{};
	// x/yは深度式A+B/zの係数、z/wは比較対象を制限するnear/far。
	DirectX::SimpleMath::Vector4 depthParams{};
};

struct ShadowFrameData
{
	ShadowPassData spots[MAX_SPOT_SHADOWS]{};
	PointShadowData points[MAX_POINT_SHADOWS]{};
	int spotCount = 0;
	int pointCount = 0;
	int renderLightCount = 0;
	int overflowLightCount = 0;
};

// PSのb6専用。VSのb1には各Passの行列だけを渡し、更新頻度を分離する。
struct ShadowSceneConstants
{
	DirectX::SimpleMath::Matrix spotViewProjection[MAX_SPOT_SHADOWS]{};
	DirectX::SimpleMath::Vector4 pointDepthParams[MAX_POINT_SHADOWS]{};
	float shadowStrength = 1.0f;
	int shadowEnabled = 0;
	float padding[2]{};
};

static_assert(sizeof(ShadowObjectConstants) == sizeof(float) * 16);
static_assert(sizeof(ShadowSceneConstants) == 816);
static_assert(offsetof(ShadowSceneConstants, pointDepthParams) == 640);
static_assert(offsetof(ShadowSceneConstants, shadowStrength) == 800);
static_assert(offsetof(ShadowSceneConstants, shadowEnabled) == 804);
