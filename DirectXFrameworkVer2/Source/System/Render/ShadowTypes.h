#pragma once

#include <SimpleMath.h>
#include <cstdint>


namespace ShadowBinding
{
	inline constexpr std::uint32_t ObjectConstantBufferSlot = 0;
	inline constexpr std::uint32_t LightConstantBufferSlot = 1;
	inline constexpr std::uint32_t SceneLightConstantBufferSlot = 6;
	inline constexpr std::uint32_t ShadowMapTextureSlot = 1;
	inline constexpr std::uint32_t ShadowSamplerSlot = 1;
}

struct ShadowObjectConstants
{
	DirectX::SimpleMath::Matrix world{};
};

struct ShadowLightConstants
{
	DirectX::SimpleMath::Matrix lightViewProjection{};
	float shadowStrength = 1.0f;
	int shadowLightIndex = -1;
	int shadowEnabled = 0;
	float padding = 0.0f;
};

static_assert(sizeof(ShadowObjectConstants) == sizeof(float) * 16);
static_assert(sizeof(ShadowLightConstants) == sizeof(float) * 20);
