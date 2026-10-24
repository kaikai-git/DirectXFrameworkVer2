#include "ScreenEffectState.h"

#include <algorithm>
#include <cmath>

float ScreenEffectState::sVisionBlurStrength = 0.0f;
float ScreenEffectState::sVisionBlurRadiusPixels = 0.0f;

void ScreenEffectState::SetVisionBlur(float strength, float maxRadiusPixels)
{
	// シェーダー側で強さの2乗や半径の乗算に使うため、NaNや範囲外の値を渡さない。
	sVisionBlurStrength = std::isfinite(strength) ? std::clamp(strength, 0.0f, 1.0f) : 0.0f;
	sVisionBlurRadiusPixels = std::isfinite(maxRadiusPixels) ? (std::max)(maxRadiusPixels, 0.0f) : 0.0f;
}

void ScreenEffectState::ClearVisionBlur()
{
	sVisionBlurStrength = 0.0f;
	sVisionBlurRadiusPixels = 0.0f;
}
