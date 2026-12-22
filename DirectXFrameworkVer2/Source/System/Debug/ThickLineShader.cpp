#include "ThickLineShader.h"
#include "Renderer.h"
#include "Physics/MathUtility.h"
#include <DirectXMath.h>
#include <algorithm>

namespace
{
	// ThickLineGeometryShader.hlslのThickLineBufferと同じ並びにする。
	// 定数バッファの大きさは16バイトの倍数でなければ作成に失敗するため、余りを埋める。
	struct ThickLineConstants
	{
		DirectX::XMFLOAT2 viewportSize;
		float lineWidth;
		float padding;
	};
	static_assert(sizeof(ThickLineConstants) % 16 == 0, "Constant buffer size must be a multiple of 16 bytes.");

	// HLSL側でThickLineBufferを置いたregister(b3)の番号。
	constexpr UINT ThickLineBufferSlot = 3;

	// 1ピクセルより細くすると、ラスタライズで線が途切れ途切れになるため、通常の線と同じ1ピクセルを下限にする。
	constexpr float MinLineWidth = 1.0f;
}

HRESULT ThickLineShader::Create()
{
	// 頂点の変換と色の出力は通常のデバッグ線と同じシェーダーを使い、間に線を広げるジオメトリシェーダーだけを挟む。
	// こうしておくと、通常のデバッグ線用に作った頂点をそのまま太線で描ける。
	const HRESULT hr = mShader.Create(
		"Shader/VertexShader.hlsl",
		"Shader/ThickLineGeometryShader.hlsl",
		"Shader/DebugLinePixelShader.hlsl",
		InputElementType::Model);
	if (FAILED(hr))
	{
		return hr;
	}

	if (!Renderer::CreateConstantBuffer(sizeof(ThickLineConstants), mConstantBuffer.ReleaseAndGetAddressOf()))
	{
		return E_FAIL;
	}
	return S_OK;
}

bool ThickLineShader::SetGPU(float lineWidth)
{
	if (!IsValid())
	{
		return false;
	}

	ID3D11DeviceContext* deviceContext = Renderer::GetDeviceContext();

	// 太さをピクセル単位で指定するため、ジオメトリシェーダーでNDCとピクセルを換算するのに描画先の大きさが要る。
	// ウィンドウと描画先の大きさが違う場合も狙った太さになるよう、今設定されているビューポートの大きさを使う。
	UINT viewportCount = 1;
	D3D11_VIEWPORT viewport{};
	deviceContext->RSGetViewports(&viewportCount, &viewport);

	// 大きさ0で換算するとシェーダーで0除算になり、頂点が無限遠へ飛ぶため描画しない。
	if (viewportCount == 0 || viewport.Width <= 0.0f || viewport.Height <= 0.0f)
	{
		return false;
	}

	ThickLineConstants constants{};
	constants.viewportSize = DirectX::XMFLOAT2(viewport.Width, viewport.Height);
	constants.lineWidth = (std::max)(MathUtility::FiniteOr(lineWidth, MinLineWidth), MinLineWidth);
	deviceContext->UpdateSubresource(mConstantBuffer.Get(), 0, nullptr, &constants, 0, 0);
	deviceContext->GSSetConstantBuffers(ThickLineBufferSlot, 1, mConstantBuffer.GetAddressOf());

	mShader.SetGPU();
	return true;
}

void ThickLineShader::Unbind()
{
	Renderer::GetDeviceContext()->GSSetShader(nullptr, nullptr, 0);
}
