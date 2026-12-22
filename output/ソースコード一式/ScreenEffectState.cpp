#include "ScreenEffectState.h"

#include <algorithm>
#include <cmath>

float ScreenEffectState::sVisionBlurStrength = 0.0f;
float ScreenEffectState::sVisionBlurRadiusPixels = 0.0f;
ScreenEffectState::DamageVignette ScreenEffectState::sDamageVignette{};

namespace
{
	/**
	 * @brief NaNや無限大を0にし、指定範囲へ収める
	 *
	 * std::clampはNaNをそのまま返すため、先に有限かどうかを確かめる。
	 * @param value 補正する値
	 * @param minimum 下限
	 * @param maximum 上限
	 * @return 範囲内の有限な値
	 */
	float SanitizeRange(float value, float minimum, float maximum)
	{
		return std::isfinite(value) ? std::clamp(value, minimum, maximum) : 0.0f;
	}
}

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

void ScreenEffectState::SetDamageVignette(const DamageVignette& vignette)
{
	// シェーダーでは補間の割合と距離の比較に使うため、NaNが混じると画面全体の色が壊れる。
	// 負の強さや境界の幅は意味を持たないので0へ寄せる。
	// 色が付き始める距離だけは、死亡時に画面中央まで色を広げるため負の値も受け付ける。
	constexpr float MaxValue = 100.0f;
	sDamageVignette.intensity = SanitizeRange(vignette.intensity, 0.0f, MaxValue);
	sDamageVignette.radius = SanitizeRange(vignette.radius, -MaxValue, MaxValue);
	sDamageVignette.smoothness = SanitizeRange(vignette.smoothness, 0.0f, MaxValue);

	// 色はそのまま補間先として出力されるため、表示できる0～1の範囲に収める。
	sDamageVignette.color = DirectX::SimpleMath::Vector3(
		SanitizeRange(vignette.color.x, 0.0f, 1.0f),
		SanitizeRange(vignette.color.y, 0.0f, 1.0f),
		SanitizeRange(vignette.color.z, 0.0f, 1.0f));
}

void ScreenEffectState::ClearDamageVignette()
{
	sDamageVignette = DamageVignette{};
}
