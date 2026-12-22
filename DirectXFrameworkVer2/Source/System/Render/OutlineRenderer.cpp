#include "OutlineRenderer.h"
#include "Renderer.h"
#include "Shader.h"
#include "Mesh.h"
#include <cmath>

using namespace DirectX::SimpleMath;

namespace
{
	struct OutlineConstants
	{
		Color color;
		float width;
		float padding[3]{};
	};
	static_assert(sizeof(OutlineConstants) == 32);
	constexpr UINT OutlineBufferSlot = 5;
}

HRESULT OutlineRenderer::Init()
{
	// 全ウィンドウ・全モデルで共通のリソースをデバイス単位で一度だけ作る。
	D3D11_RASTERIZER_DESC desc{};
	desc.FillMode = D3D11_FILL_SOLID;
	desc.CullMode = D3D11_CULL_FRONT;
	desc.DepthClipEnable = TRUE;
	HRESULT hr = Renderer::GetDevice()->CreateRasterizerState(&desc, mRasterizerState.GetAddressOf());
	if (FAILED(hr)) return hr;

	Shader shader;
	std::vector<D3D11_INPUT_ELEMENT_DESC> layout = shader.GetLayoutDescription(InputElementType::Model);
	hr = Renderer::CreateVertexShader(mVertexShader.GetAddressOf(), mInputLayout.GetAddressOf(),
		layout.data(), static_cast<UINT>(layout.size()), "Shader/OutlineVertexShader.hlsl");
	if (FAILED(hr)) return hr;

	hr = Renderer::CreatePixelShader(mPixelShader.GetAddressOf(), "Shader/OutlinePixelShader.hlsl");
	if (FAILED(hr)) return hr;

	return Renderer::CreateConstantBuffer(sizeof(OutlineConstants), mConstantBuffer.GetAddressOf()) ? S_OK : E_FAIL;
}

void OutlineRenderer::Draw(ID3D11DeviceContext* context, const std::vector<Subset>& subsets, float width, const Color& color)
{
	if (subsets.empty() || !std::isfinite(width) || width <= 0.0f || color.w <= 0.0f ||
		!mVertexShader || !mPixelShader || !mInputLayout ||
		!mRasterizerState || !mConstantBuffer)
	{
		return;
	}

	// 呼び出し時点の状態を保存。後続モデル、デバッグ、UIへ設定を漏らさない。
	ComPtr<ID3D11RasterizerState> rasterizer;
	ComPtr<ID3D11DepthStencilState> depth;
	ComPtr<ID3D11BlendState> blend;
	ComPtr<ID3D11VertexShader> vertexShader;
	ComPtr<ID3D11PixelShader> pixelShader;
	ComPtr<ID3D11InputLayout> inputLayout;
	ComPtr<ID3D11Buffer> vertexConstants;
	ComPtr<ID3D11Buffer> pixelConstants;
	UINT stencilRef = 0;
	UINT sampleMask = 0;
	FLOAT blendFactor[4]{};
	context->RSGetState(rasterizer.GetAddressOf());
	context->OMGetDepthStencilState(depth.GetAddressOf(), &stencilRef);
	context->OMGetBlendState(blend.GetAddressOf(), blendFactor, &sampleMask);
	context->VSGetShader(vertexShader.GetAddressOf(), nullptr, nullptr);
	context->PSGetShader(pixelShader.GetAddressOf(), nullptr, nullptr);
	context->IAGetInputLayout(inputLayout.GetAddressOf());
	context->VSGetConstantBuffers(OutlineBufferSlot, 1, vertexConstants.GetAddressOf());
	context->PSGetConstantBuffers(OutlineBufferSlot, 1, pixelConstants.GetAddressOf());

	const OutlineConstants constants{ color, width };
	context->UpdateSubresource(mConstantBuffer.Get(), 0, nullptr, &constants, 0, 0);
	context->VSSetConstantBuffers(OutlineBufferSlot, 1, mConstantBuffer.GetAddressOf());
	context->PSSetConstantBuffers(OutlineBufferSlot, 1, mConstantBuffer.GetAddressOf());
	context->VSSetShader(mVertexShader.Get(), nullptr, 0);
	context->PSSetShader(mPixelShader.Get(), nullptr, 0);
	context->IASetInputLayout(mInputLayout.Get());
	context->RSSetState(mRasterizerState.Get());
	// 通常モデルの深度で内側を隠す。深度を書き込み、後から描く奥の物体による上書きも防ぐ。
	Renderer::SetDepthState(DepthState::ReadWrite);
	Renderer::SetBlendState(BlendState::AlphaBlend);
	for (const Subset& subset : subsets)
	{
		context->DrawIndexed(subset.indexNum, subset.indexBase, subset.vertexBase);
	}

	context->RSSetState(rasterizer.Get());
	context->OMSetDepthStencilState(depth.Get(), stencilRef);
	context->OMSetBlendState(blend.Get(), blendFactor, sampleMask);
	context->VSSetShader(vertexShader.Get(), nullptr, 0);
	context->PSSetShader(pixelShader.Get(), nullptr, 0);
	context->IASetInputLayout(inputLayout.Get());
	context->VSSetConstantBuffers(OutlineBufferSlot, 1, vertexConstants.GetAddressOf());
	context->PSSetConstantBuffers(OutlineBufferSlot, 1, pixelConstants.GetAddressOf());
}

