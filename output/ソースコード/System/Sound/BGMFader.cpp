#include "BGMFader.h"
#include <algorithm>
#include <cmath>

void BGMFader::StartFade(BGMLabel label, float targetVolume, float seconds, bool stopWhenDone)
{
	FadeState& state = mStates[static_cast<std::size_t>(label)];
	state.targetVolume = std::clamp(targetVolume, 0.0f, 1.0f);
	state.stopWhenDone = stopWhenDone && state.targetVolume == 0.0f;
	state.stopRequested = false;

	if (seconds <= 0.0f || state.volume == state.targetVolume)
	{
		state.volume = state.targetVolume;
		state.changePerSecond = 0.0f;
		state.stopRequested = state.stopWhenDone;
		return;
	}

	// 中断したフェードの現在音量を起点にし、再指定時に音量が飛ばないようにする。
	state.changePerSecond = std::fabs(state.targetVolume - state.volume) / seconds;
}

void BGMFader::SetVolumeImmediately(BGMLabel label, float volume)
{
	FadeState& state = mStates[static_cast<std::size_t>(label)];
	state.volume = std::clamp(volume, 0.0f, 1.0f);
	state.targetVolume = state.volume;
	state.changePerSecond = 0.0f;
	state.stopWhenDone = false;
	state.stopRequested = false;
}

void BGMFader::Update(float deltaTime)
{
	if (deltaTime <= 0.0f)
	{
		return;
	}

	for (FadeState& state : mStates)
	{
		if (state.volume == state.targetVolume)
		{
			continue;
		}

		// 目標を越えないよう移動量を制限し、到達したフレームで停止を通知する。
		const float step = state.changePerSecond * deltaTime;
		if (state.volume < state.targetVolume)
		{
			state.volume = std::min(state.volume + step, state.targetVolume);
		}
		else
		{
			state.volume = std::max(state.volume - step, state.targetVolume);
		}

		if (state.volume == state.targetVolume && state.stopWhenDone)
		{
			state.stopRequested = true;
		}
	}
}

float BGMFader::GetVolume(BGMLabel label) const
{
	return mStates[static_cast<std::size_t>(label)].volume;
}

bool BGMFader::ConsumeStopRequest(BGMLabel label)
{
	FadeState& state = mStates[static_cast<std::size_t>(label)];
	if (!state.stopRequested)
	{
		return false;
	}

	state.stopRequested = false;
	state.stopWhenDone = false;
	return true;
}

bool BGMFader::IsStopping(BGMLabel label) const
{
	return mStates[static_cast<std::size_t>(label)].stopWhenDone;
}

void BGMFader::Reset()
{
	mStates = {};
}
