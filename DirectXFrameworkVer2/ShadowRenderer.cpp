#include "ShadowRenderer.h"

#include "Renderer.h"
#include "Shader.h"

#include <utility>
#include <vector>

/**
 * @brief Shadow Passに必要なGPUリソースを作成し、ShadowRendererを利用可能にする
 * @return 初期化に成功した場合はS_OK、それ以外は失敗したHRESULT
 */
HRESULT ShadowRenderer::Initialize()
{
	mIsInitialized = false;

	// 再初期化時に古いビューやステートをGetAddressOfへ渡さないよう、
	// 以前のGPUリソースを先に破棄して作成単位をそろえる。
	ReleaseShadowMapResources();
	mShadowVertexShader.Reset();
	mShadowInputLayout.Reset();
	mShadowObjectBuffer.Reset();
	mShadowLightBuffer.Reset();
	mShadowRasterizerState.Reset();
	mShadowDepthStencilState.Reset();
	//mShadowBlendState.Reset();
	mShadowSampler.Reset();

	HRESULT hr = CreatePipelineResources();
	if (FAILED(hr))
	{
		ReleaseShadowMapResources();
		return hr;
	}

	// Pipeline Resource作成後にShadowMapを作ることで、途中で失敗した場合も
	// 不完全なShadowRendererを利用可能状態として公開しない。
	hr = CreateShadowMapResources(mResolution);
	if (FAILED(hr))
	{
		return hr;
	}

	mIsInitialized = true;
	return S_OK;
}


/**
 * @brief ShadowMapを指定解像度で再生成する
 * @param resolution ShadowMapの幅と高さに使用する解像度
 * @return 解像度が対応していて、再生成に成功した場合はtrue
 */
bool ShadowRenderer::SetResolution(std::uint32_t resolution)
{
	if (!IsSupportedResolution(resolution))
	{
		return false;
	}

	if (!mIsInitialized)
	{
		mResolution = resolution;
		return true;
	}

	if (mResolution == resolution)
	{
		return true;
	}

	// 前のScene PassがShadowMapをSRVとして参照している可能性があるため、
	// 再生成前にSRVを解除してDSVとの同時Bindを避ける。
	ID3D11ShaderResourceView* nullResources[] = { nullptr };
	Renderer::GetDeviceContext()->PSSetShaderResources(
		ShadowBinding::ShadowMapTextureSlot,
		1,
		nullResources);

	if (FAILED(CreateShadowMapResources(resolution)))
	{
		return false;
	}

	mResolution = resolution;
	return true;
}

/**
 * @brief Shadow Passで共有するShader、ConstantBuffer、描画Stateを作成する
 * @return GPUリソースの作成に成功した場合はS_OK、それ以外は失敗したHRESULT
 */
HRESULT ShadowRenderer::CreatePipelineResources()
{
	// Shadow用の頂点入力はShader側で一元管理
	std::vector<D3D11_INPUT_ELEMENT_DESC> inputLayout = Shader::GetLayoutDescription(InputElementType::SHADOW);

	HRESULT hr = Renderer::CreateVertexShader(
		mShadowVertexShader.GetAddressOf(),
		mShadowInputLayout.GetAddressOf(),
		inputLayout.data(),
		static_cast<UINT>(inputLayout.size()),
		"Shader/ShadowVertexShader.hlsl");
	if (FAILED(hr))
	{
		return hr;
	}

	// Worldはオブジェクトごと、Light View ProjectionはPassごとに更新するため、
	// 更新頻度の異なる値を別のConstantBufferとして管理する。
	D3D11_BUFFER_DESC bufferDesc{};
	bufferDesc.Usage = D3D11_USAGE_DEFAULT;
	bufferDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
	bufferDesc.ByteWidth = sizeof(ShadowObjectConstants);

	hr = Renderer::GetDevice()->CreateBuffer(
		&bufferDesc,
		nullptr,
		mShadowObjectBuffer.GetAddressOf());
	if (FAILED(hr))
	{
		return hr;
	}

	bufferDesc.ByteWidth = sizeof(ShadowLightConstants);
	hr = Renderer::GetDevice()->CreateBuffer(
		&bufferDesc,
		nullptr,
		mShadowLightBuffer.GetAddressOf());
	if (FAILED(hr))
	{
		return hr;
	}

	D3D11_RASTERIZER_DESC rasterizerDesc{};
	rasterizerDesc.FillMode = D3D11_FILL_SOLID;
	rasterizerDesc.CullMode = D3D11_CULL_FRONT;
	rasterizerDesc.DepthClipEnable = TRUE;
	// 深度比較の丸め誤差で描画面自身が影になる現象を抑える。
	rasterizerDesc.DepthBias = 100;
	rasterizerDesc.SlopeScaledDepthBias = 2.0f;
	hr = Renderer::GetDevice()->CreateRasterizerState(
		&rasterizerDesc,
		mShadowRasterizerState.GetAddressOf());
	if (FAILED(hr))
	{
		return hr;
	}

	D3D11_DEPTH_STENCIL_DESC depthStencilDesc{};
	// 色を書き出さず、ライトから見た最前面の深度だけをShadowMapへ記録する。
	depthStencilDesc.DepthEnable = TRUE;
	depthStencilDesc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
	depthStencilDesc.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
	depthStencilDesc.StencilEnable = FALSE;
	hr = Renderer::GetDevice()->CreateDepthStencilState(
		&depthStencilDesc,
		mShadowDepthStencilState.GetAddressOf());
	if (FAILED(hr))
	{
		return hr;
	}

	D3D11_SAMPLER_DESC samplerDesc{};
	// UV範囲外を反対側へWrapすると、ShadowMap外の領域が誤って遮蔽されるため、
	// 境界では光が当たっている深度として扱えるBorder設定を使用する。
	samplerDesc.Filter = D3D11_FILTER_COMPARISON_MIN_MAG_MIP_POINT;
	samplerDesc.AddressU = D3D11_TEXTURE_ADDRESS_BORDER;
	samplerDesc.AddressV = D3D11_TEXTURE_ADDRESS_BORDER;
	samplerDesc.AddressW = D3D11_TEXTURE_ADDRESS_BORDER;
	samplerDesc.ComparisonFunc = D3D11_COMPARISON_LESS_EQUAL;
	samplerDesc.BorderColor[0] = 1.0f;
	samplerDesc.BorderColor[1] = 1.0f;
	samplerDesc.BorderColor[2] = 1.0f;
	samplerDesc.BorderColor[3] = 1.0f;
	samplerDesc.MinLOD = 0.0f;
	samplerDesc.MaxLOD = D3D11_FLOAT32_MAX;
	hr = Renderer::GetDevice()->CreateSamplerState(
		&samplerDesc,
		mShadowSampler.GetAddressOf());

	return hr;
}

/**
 * @brief ShadowMapの深度TextureとDSV、SRVを指定解像度で作成する
 * @param resolution ShadowMapの幅と高さに使用する解像度
 * @return GPUリソースの作成に成功した場合はS_OK、それ以外は失敗したHRESULT
 */
HRESULT ShadowRenderer::CreateShadowMapResources(std::uint32_t resolution)
{
	//解像度が対応しているか調べる
	if (!IsSupportedResolution(resolution))
	{
		return E_INVALIDARG;
	}

	D3D11_TEXTURE2D_DESC textureDesc{};
	textureDesc.Width = resolution;
	textureDesc.Height = resolution;
	textureDesc.MipLevels = 1;
	textureDesc.ArraySize = 1;
	// DSVとSRVで同じ深度データを共有するため、テクスチャ本体はTypelessにする。
	textureDesc.Format = DXGI_FORMAT_R32_TYPELESS;
	textureDesc.SampleDesc.Count = 1;
	textureDesc.Usage = D3D11_USAGE_DEFAULT;
	textureDesc.BindFlags =
		D3D11_BIND_DEPTH_STENCIL |
		D3D11_BIND_SHADER_RESOURCE;

	ComPtr<ID3D11Texture2D> shadowMap;
	HRESULT hr = Renderer::GetDevice()->CreateTexture2D(
		&textureDesc,
		nullptr,
		shadowMap.GetAddressOf());
	if (FAILED(hr))
	{
		return hr;
	}

	D3D11_DEPTH_STENCIL_VIEW_DESC dsvDesc{};
	dsvDesc.Format = DXGI_FORMAT_D32_FLOAT;
	dsvDesc.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;

	ComPtr<ID3D11DepthStencilView> shadowMapDSV;
	hr = Renderer::GetDevice()->CreateDepthStencilView(
		shadowMap.Get(),
		&dsvDesc,
		shadowMapDSV.GetAddressOf());
	if (FAILED(hr))
	{
		return hr;
	}

	D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc{};
	srvDesc.Format = DXGI_FORMAT_R32_FLOAT;
	srvDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
	srvDesc.Texture2D.MipLevels = 1;

	ComPtr<ID3D11ShaderResourceView> shadowMapSRV;
	hr = Renderer::GetDevice()->CreateShaderResourceView(
		shadowMap.Get(),
		&srvDesc,
		shadowMapSRV.GetAddressOf());
	if (FAILED(hr))
	{
		return hr;
	}

	// すべてのView作成が成功した後に差し替え、失敗時は既存ShadowMapを維持する。
	mShadowMap = std::move(shadowMap);
	mShadowMapDSV = std::move(shadowMapDSV);
	mShadowMapSRV = std::move(shadowMapSRV);
	return S_OK;
}

/**
 * @brief ShadowMap本体と深度・Shader Resource Viewを解放する
 */
void ShadowRenderer::ReleaseShadowMapResources()
{
	mShadowMapSRV.Reset();
	mShadowMapDSV.Reset();
	mShadowMap.Reset();
}

/**
 * @brief ShadowMapで使用できる解像度か判定する
 * @param resolution 判定対象の解像度
 * @return 256、512、1024、2048のいずれかであればtrue
 */
bool ShadowRenderer::IsSupportedResolution(std::uint32_t resolution)
{
	switch (resolution)
	{
	case 256:
	case 512:
	case 1024:
	case 2048:
		return true;
	default:
		return false;
	}
}
