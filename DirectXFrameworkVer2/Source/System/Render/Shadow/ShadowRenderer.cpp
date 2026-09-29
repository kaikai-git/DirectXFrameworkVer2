#include "ShadowRenderer.h"

#include "Renderer.h"
#include "Shader.h"
#include "Mesh.h"

#include <imgui.h>

#include <iterator>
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
	mShadowBlendState.Reset();
	mShadowSampler.Reset();

	//Shadow描画に共通して必要なGPU状態を作成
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
	// Shadow Pass中はDSVが描画先として使われているため、実行中のResource差し替えを拒否する。
	if (mPassActive)
	{
		return false;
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
		// 再生成に失敗した場合は旧Resourceを維持し、Scene Passからも引き続き参照できるように戻す。
		BindSceneResources();
		return false;
	}

	mResolution = resolution;
	if (ID3D11DeviceContext* context = Renderer::GetDeviceContext())
	{
		// 再生成直後の未定義深度が1フレームだけ誤った影として見えないよう、未遮蔽値の１でくりあする
		context->ClearDepthStencilView(
			mShadowMapDSV.Get(),
			D3D11_CLEAR_DEPTH,
			1.0f,
			0);
	}
	return true;
}

bool ShadowRenderer::Begin(const ShadowLightConstants& lightConstants)
{
	if (!mIsInitialized || mPassActive || !mShadowLightBuffer)
	{
		return false;
	}

	ID3D11DeviceContext* context = Renderer::GetDeviceContext();
	if (!context)
	{
		return false;
	}

	// Shadow Passを実行しないフレームでもScene PassのPS b4が古いLight情報を参照しないよう、
	// そのフレームの有効状態を先に更新する。行列のTransposeは通常のShader規約に合わせる。
	// 同じLightVPをPass内の全Casterで使うため、Transposeしてb1へ一度だけ更新する。
	ShadowLightConstants gpuLightConstants = lightConstants;
	gpuLightConstants.lightViewProjection = lightConstants.lightViewProjection.Transpose();
	gpuLightConstants.shadowStrength = mShadowStrength;
	// ImGuiの無効化をScene Passにも反映できるよう、Passを省略する前にGPU用設定へ反映する。
	if (!mShadowEnabled)
	{
		gpuLightConstants.shadowEnabled = 0;
		gpuLightConstants.shadowLightIndex = -1;
	}
	context->UpdateSubresource(
		mShadowLightBuffer.Get(),
		0,
		nullptr,
		&gpuLightConstants,
		0,
		0);

	if (!mShadowMapDSV ||
		!mShadowVertexShader ||
		!mShadowInputLayout ||
		!mShadowObjectBuffer ||
		!mShadowRasterizerState ||
		!mShadowDepthStencilState ||
		!mShadowBlendState ||
		gpuLightConstants.shadowEnabled == 0 ||
		gpuLightConstants.shadowLightIndex < 0)
	{
		return false;
	}

	// Scene PassでShadowMapをSRV参照したままだと同じTextureをDSVにできないため、
	// 書き込み前にPSの該当Slotから解除する。
	ID3D11ShaderResourceView* nullResources[] = { nullptr };
	context->PSSetShaderResources(
		ShadowBinding::ShadowMapTextureSlot,
		1,
		nullResources);

	// 色出力を使わずShadowMapだけへ深度を記録する。
	context->OMSetRenderTargets(
		0,
		nullptr,
		mShadowMapDSV.Get());

	D3D11_VIEWPORT viewport{};
	viewport.Width = static_cast<float>(mResolution);
	viewport.Height = static_cast<float>(mResolution);
	viewport.MinDepth = 0.0f;
	viewport.MaxDepth = 1.0f;
	viewport.TopLeftX = 0.0f;
	viewport.TopLeftY = 0.0f;
	context->RSSetViewports(1, &viewport);

	// 前フレームの深度を残すと、その深度が今フレームの遮蔽判定へ混ざるため、
	// Shadow Passごとに全画素を未遮蔽の深度へ戻す。
	context->ClearDepthStencilView(
		mShadowMapDSV.Get(),
		D3D11_CLEAR_DEPTH,
		1.0f,
		0);

	// Shadow Passが直前のPassのRasterizer / Depth / Blend設定に依存しないよう、
	// 深度書き込みに必要な状態を明示的に設定する。
	//todo パスごとのインターフェイスを作成して明示的に切り替えし忘れないほうがいいかも？？？
	context->RSSetState(mShadowRasterizerState.Get());
	context->OMSetDepthStencilState(mShadowDepthStencilState.Get(), 0);
	const FLOAT blendFactor[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
	context->OMSetBlendState(mShadowBlendState.Get(), blendFactor, 0xffffffff);

	// 前の描画Passに残ったShader Stageが頂点処理へ介入しないよう、
	// 深度生成に使わないStageを明示的に無効化する。
	context->VSSetShader(mShadowVertexShader.Get(), nullptr, 0);
	context->PSSetShader(nullptr, nullptr, 0);
	context->GSSetShader(nullptr, nullptr, 0);
	context->HSSetShader(nullptr, nullptr, 0);
	context->DSSetShader(nullptr, nullptr, 0);
	context->IASetInputLayout(mShadowInputLayout.Get());
	context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

	ID3D11Buffer* shadowObjectBuffer = mShadowObjectBuffer.Get();
	context->VSSetConstantBuffers(
		ShadowBinding::ObjectConstantBufferSlot,
		1,
		&shadowObjectBuffer);
	ID3D11Buffer* shadowLightBuffer = mShadowLightBuffer.Get();
	context->VSSetConstantBuffers(
		ShadowBinding::LightConstantBufferSlot,
		1,
		&shadowLightBuffer);

	mPassActive = true;
	return true;
}


/**
 * @brief 指定したワールド行列とSubset範囲でメッシュの深度を描画する
 * @param world 描画対象のワールド行列
 * @param subsets インデックス描画範囲の一覧
 */
void ShadowRenderer::DrawMesh(
	const DirectX::SimpleMath::Matrix& world,
	const std::vector<SUBSET>& subsets)
{
	if (!mIsInitialized ||
		!mPassActive ||
		!mShadowObjectBuffer)
	{
		return;
	}

	ID3D11DeviceContext* context = Renderer::GetDeviceContext();
	if (!context)
	{
		return;
	}

	// このMeshのWorld MatrixをHLSLへ渡すためTransposeする。
	ShadowObjectConstants gpuObjectConstants{};
	gpuObjectConstants.world = world.Transpose();

	//VSb0で使用するShadow Object Bufferの中身を更新する。
	context->UpdateSubresource
	(
		mShadowObjectBuffer.Get(),
		0,
		nullptr,
		&gpuObjectConstants,
		0,
		0
	);

	//Shadow Object Bufferをセットする。
	ID3D11Buffer* shadowObjectBuffer = mShadowObjectBuffer.Get();
	context->VSSetConstantBuffers
	(
		ShadowBinding::ObjectConstantBufferSlot,
		1,
		&shadowObjectBuffer
	);

	//GPUに描画命令
	for (const SUBSET& subset : subsets)
	{
		//ShadowMapへポリゴンをかく
		context->DrawIndexed
		(
			subset.indexNum,
			subset.indexBase,
			subset.vertexBase
		);
	}
}

/**
 * @brief Shadow Passの実行状態を終了する
 */
void ShadowRenderer::End()
{
	mPassActive = false;
}

/**
 * @brief 通常Scene Passから参照するShadow用リソースをixelShaderへ渡す
 */
void ShadowRenderer::BindSceneResources()
{
	ID3D11DeviceContext* context = Renderer::GetDeviceContext();
	if (!context)
	{
		return;
	}

	ID3D11ShaderResourceView* shadowMap = mShadowMapSRV.Get();
	context->PSSetShaderResources(
		ShadowBinding::ShadowMapTextureSlot,
		1,
		&shadowMap);

	ID3D11SamplerState* shadowSampler = mShadowSampler.Get();
	context->PSSetSamplers(
		ShadowBinding::ShadowSamplerSlot,
		1,
		&shadowSampler);

	ID3D11Buffer* shadowLightBuffer = mShadowLightBuffer.Get();
	context->PSSetConstantBuffers(
		ShadowBinding::SceneLightConstantBufferSlot,
		1,
		&shadowLightBuffer);
}


/**
 * @brief Shadow Passの動作設定を操作するデバッグウィンドウを描画する
 *
 * 解像度変更時は新しいShadowMapをすぐScene Passへ結び直し、同じフレームで未設定のViewを参照しないようにする。
 */
void ShadowRenderer::DebugWindow()
{
	ImGui::SetNextWindowSize(ImVec2(320.0f, 180.0f), ImGuiCond_Once);
	if (!ImGui::Begin("Shadow Settings"))
	{
		ImGui::End();
		return;
	}

	ImGui::Checkbox("Enable Shadows", &mShadowEnabled);
	ImGui::SliderFloat("Shadow Strength", &mShadowStrength, 0.0f, 1.0f);

	static constexpr std::uint32_t resolutions[] = { 256, 512, 1024, 2048 };
	static constexpr const char* resolutionLabels[] = {
		"256 x 256",
		"512 x 512",
		"1024 x 1024",
		"2048 x 2048"
	};
	int selectedResolution = 0;
	for (int i = 0; i < static_cast<int>(std::size(resolutions)); ++i)
	{
		if (resolutions[i] == mResolution)
		{
			selectedResolution = i;
			break;
		}
	}

	if (ImGui::Combo(
		"Shadow Map Resolution",
		&selectedResolution,
		resolutionLabels,
		static_cast<int>(std::size(resolutionLabels))))
	{
		if (SetResolution(resolutions[selectedResolution]))
		{
			BindSceneResources();
		}
	}

	ImGui::Text("Current: %u x %u", mResolution, mResolution);

	//ImGui::Image(GetShadowMapSRV(),ImVec2(256, 256));
	ImGui::End();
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

	//影を綺麗に作るために、カリングを表側にして、深度の丸め誤差で描画面自身が影になる現象を抑える。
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

	//ライトから見て一番手前にあるものの深度を記録する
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

	// Shadow PassはRTVを持たないが、後続PassのBlend設定に依存しないようStateを用意する。
	D3D11_BLEND_DESC blendDesc{};
	blendDesc.AlphaToCoverageEnable = FALSE;
	blendDesc.IndependentBlendEnable = FALSE;
	blendDesc.RenderTarget[0].BlendEnable = FALSE;
	blendDesc.RenderTarget[0].RenderTargetWriteMask = 0;
	hr = Renderer::GetDevice()->CreateBlendState(
		&blendDesc,
		mShadowBlendState.GetAddressOf());
	if (FAILED(hr))
	{
		return hr;
	}

	D3D11_SAMPLER_DESC samplerDesc{};
	// UV範囲外を反対側へWrapすると、ShadowMap外の領域が誤って遮蔽されるため、
	// 境界では光が当たっている深度として扱えるBorder設定を使用する。
	samplerDesc.Filter = D3D11_FILTER_COMPARISON_MIN_MAG_MIP_POINT;	//ShadowMapなどの深度値を比較しながらサンプリングするためのフィルタ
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
