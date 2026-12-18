#include "TelevisionScreenRenderer.h"
#include "System/GameLoop/GameTime.h"
#include <algorithm>
#include <cmath>

namespace
{
	// HLSLのTelevisionBufferと同じ16バイト配置を維持する。
	struct ScreenConstants
	{
		float time;
		float brightness;
		float noiseFramesPerSecond;
		float padding;
	};
	static_assert(sizeof(ScreenConstants) == 16);
}

TelevisionScreenRenderer::TelevisionScreenRenderer(GameObject* owner, int updateOrder)
	: MeshRenderer(owner, updateOrder)
{
	RegisterFloatProperty("Brightness", "画面の明るさ", mBrightness, 0.01f, 0.0f, 2.0f);
	RegisterFloatProperty("NoiseFramesPerSecond", "砂嵐のフレームレート (コマ/秒)", mNoiseFramesPerSecond, 1.0f, 1.0f, 60.0f);
}

void TelevisionScreenRenderer::StartRuntime()
{
	mAnimationTime = 0.0f;
}

void TelevisionScreenRenderer::UpdateRuntime()
{
	const float deltaTime = Time::GetDeltaTime();
	// 非有限値を剰余に渡すと以降のフレームもNaNになるため、そのフレームだけ演出時間を進めない。
	if (mIsPoweredOn && std::isfinite(deltaTime))
	{
		// 長時間起動しても浮動小数点の精度が落ちないよう、演出時間だけを一分で循環させる。
		mAnimationTime = std::fmod(mAnimationTime + std::fmod(deltaTime, 60.0f), 60.0f);
	}
}

void TelevisionScreenRenderer::SetPoweredOn(bool poweredOn)
{
	if (mIsPoweredOn != poweredOn)
	{
		mIsPoweredOn = poweredOn;
		mAnimationTime = 0.0f;
	}
}

/**
 * @brief 点灯時だけ専用シェーダーと個体別の定数を使い、本体や他のテレビの描画を変えない
 * @return 必要なGPU資源を設定できた場合true
 */
bool TelevisionScreenRenderer::BindDrawShader()
{
	if (!mIsPoweredOn)
	{
		return MeshRenderer::BindDrawShader();
	}
	if (!mTriedCreateShader)
	{
		// 失敗しても毎フレーム再コンパイルせず、消灯時の通常描画へ戻せる状態を保つ。
		mTriedCreateShader = true;
		if (FAILED(mScreenShader.Create("Shader/ModelVertexShader.hlsl",
			"Shader/TelevisionPixelShader.hlsl", InputElementType::Model)) ||
			!Renderer::CreateConstantBuffer(sizeof(ScreenConstants), mScreenBuffer.GetAddressOf()))
		{
			return false;
		}
	}
	if (!mScreenShader.IsValid() || !mScreenBuffer)
	{
		return false;
	}
	const ScreenConstants constants{
		mAnimationTime,
		std::isfinite(mBrightness) ? std::clamp(mBrightness, 0.0f, 2.0f) : 0.75f,
		std::isfinite(mNoiseFramesPerSecond) ? std::clamp(mNoiseFramesPerSecond, 1.0f, 60.0f) : 24.0f,
		0.0f
	};
	auto* context = Renderer::GetDeviceContext();
	context->UpdateSubresource(mScreenBuffer.Get(), 0, nullptr, &constants, 0, 0);
	context->PSSetConstantBuffers(7, 1, mScreenBuffer.GetAddressOf());
	mScreenShader.SetGPU();
	return true;
}
