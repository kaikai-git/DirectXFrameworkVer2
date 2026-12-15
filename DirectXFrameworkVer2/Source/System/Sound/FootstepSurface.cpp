#include "FootstepSurface.h"
#include <algorithm>
#include <cmath>
#include <numbers>

/**
 * @details
 * - 材質ごとに共鳴周波数と余韻の長さを設定する。
 * - 各チャンネルに独立したフィルターを適用し、元と同じ長さの音声を作る。
 */
std::vector<int16_t> MakeFootstepSamples(std::span<const int16_t> samples,
	unsigned int channels, unsigned int rate, FootstepSurface surface)
{
	// 接地の立ち上がりで二つの共鳴を励起する。金属は長く、タイルは高く短く響かせる。
	struct Tone
	{
		float lowHz, highHz, decaySeconds, resonance, dry, lowPassHz;
	};
	Tone tone{};
	switch (surface)
	{
	case FootstepSurface::Wood:     tone = { 180, 420, 0.034f, 0.16f, 0.86f, 4200 }; break;
	case FootstepSurface::Tile:     tone = { 980, 2420, 0.017f, 0.19f, 0.92f, 10500 }; break;
	case FootstepSurface::Carpet:   tone = { 100, 200, 0.01f, 0, 0.60f, 750 }; break;
	case FootstepSurface::Metal:    tone = { 640, 1530, 0.11f, 0.23f, 0.78f, 8500 }; break;
	case FootstepSurface::Concrete: tone = { 115, 260, 0.022f, 0.13f, 0.93f, 2800 }; break;
	default: return {};
	}
	if (!channels || !rate || samples.empty() || samples.size() % channels) return {};
	const float factor = 2.0f * std::numbers::pi_v<float> / rate;
	const float blend = 1.0f - std::exp(-factor * tone.lowPassHz);
	const float decay = std::exp(-1.0f / (tone.decaySeconds * rate));
	const float a = 2 * decay * std::cos(factor * tone.lowHz);
	const float b = 2 * decay * std::cos(factor * tone.highHz);
	std::vector<int16_t> result(samples.size());
	for (unsigned int channel = 0; channel < channels; ++channel)
	{
		float low = 0, old = 0, x = 0, xOld = 0, y = 0, yOld = 0;
		for (size_t i = channel; i < samples.size(); i += channels)
		{
			const float sample = samples[i] / 32768.0f;
			low += blend * (sample - low);
			const float impulse = sample - old;
			old = sample;
			const float nextX = a * x - decay * decay * xOld + impulse;
			const float nextY = b * y - decay * decay * yOld + impulse;
			xOld = x;
			yOld = y;
			x = nextX;
			y = nextY;
			// 共鳴のピークだけを制限し、素材の末尾で共鳴が途切れるクリック音を防ぐ。
			const float tail = (std::min)(1.0f, static_cast<float>((samples.size() - i) / channels) * 200.0f / rate);
			const float wet = tone.resonance * std::tanh((x + y) * 0.32f) * tail;
			result[i] = static_cast<int16_t>(32767 * std::clamp(tone.dry * low + wet, -1.0f, 1.0f));
		}
	}
	return result;
}
