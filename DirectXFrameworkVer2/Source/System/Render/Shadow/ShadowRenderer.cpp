#include "ShadowRenderer.h"
#include "Renderer.h"
#include "Shader.h"
#include "Mesh.h"
#include <imgui.h>
#include <iterator>
#include <utility>
#include <vector>

/**
 * @brief 共通GPU状態とスポット・ポイントの影配列を作成する
 * @return 初期化結果
 */
HRESULT ShadowRenderer::Initialize()
{
	mIsInitialized = false;
	mFrameEnabled = false;
	mPassActive = false;
	// 再初期化時に古いビューやステートをGetAddressOfへ渡さないよう、以前のGPUリソースを先に破棄する。
	ReleaseShadowMapResources();
	mShadowVertexShader.Reset();
	mShadowInputLayout.Reset();
	mShadowObjectBuffer.Reset();
	mShadowLightBuffer.Reset();
	mShadowSceneBuffer.Reset();
	mShadowRasterizerState.Reset();
	mShadowDepthStencilState.Reset();
	mShadowBlendState.Reset();
	mShadowSampler.Reset();
	HRESULT hr = CreatePipelineResources();
	if (FAILED(hr)) return hr;
	hr = CreateShadowMapResources(mSpotResolution, false);
	if (FAILED(hr)) return hr;
	hr = CreateShadowMapResources(mPointResolution, true);
	if (FAILED(hr))
	{
		ReleaseShadowMapResources();
		return hr;
	}
	// 共通状態と両種類の影配列がすべて揃ってから、利用可能状態として公開する。
	mIsInitialized = true;
	return S_OK;
}

/**
 * @brief 解像度変更を次フレームへ予約し、ウィンドウ間で共有する影の内容を維持する
 * @param resolution 一辺の解像度
 * @param point ポイント影の場合true
 * @return 対応する解像度の場合true
 */
bool ShadowRenderer::SetResolution(std::uint32_t resolution, bool point)
{
	if (!IsSupportedResolution(resolution)) return false;
	(point ? mPointResolution : mSpotResolution) = resolution;
	return true;
}

/**
 * @brief 影配列の設定を反映し、影が無いフレームもGPU定数と統計を更新する
 * @param frame 今フレームの影と描画ライト数
 */
void ShadowRenderer::BeginFrame(const ShadowFrameData& frame)
{
	mPassCount = mDrawCount = mCulledDrawCount = 0;
	mSpotCount = mPointCount = 0;
	mRenderLightCount = frame.renderLightCount;
	mOverflowLightCount = frame.overflowLightCount;
	mFrameEnabled = false;
	// 実行中のPassが参照するリソースと定数を、フレーム更新で差し替えない。
	if (!mIsInitialized || mPassActive) return;
	ID3D11DeviceContext* context = Renderer::GetDeviceContext();
	if (!context) return;

	// 前フレームのScene Passによる参照を外し、配列の差し替えとDSV書き込みを安全にする。
	ID3D11ShaderResourceView* nullResources[2] = { nullptr, nullptr };
	context->PSSetShaderResources(ShadowBinding::ShadowMapTextureSlot, 2, nullResources);
	if (mSpotResolution != mSpotMap.resolution || mPointResolution != mPointMap.resolution)
	{
		mResolutionFailed = false;
		// 種類ごとに成功時だけ差し替え、失敗した種類は旧解像度で描画を継続する。
		if (mSpotResolution != mSpotMap.resolution && FAILED(CreateShadowMapResources(mSpotResolution, false)))
		{
			mSpotResolution = mSpotMap.resolution;
			mResolutionFailed = true;
		}
		if (mPointResolution != mPointMap.resolution && FAILED(CreateShadowMapResources(mPointResolution, true)))
		{
			mPointResolution = mPointMap.resolution;
			mResolutionFailed = true;
		}
	}

	ShadowSceneConstants constants{};
	// CPUの行ベクトル行列を、既存HLSLの列優先格納規約へ転置して送る。
	for (int i = 0; i < frame.spotCount; ++i)
		constants.spotViewProjection[i] = frame.spots[i].lightViewProjection.Transpose();
	for (int i = 0; i < frame.pointCount; ++i)
		constants.pointDepthParams[i] = frame.points[i].depthParams;
	mFrameEnabled = mShadowEnabled && (frame.spotCount > 0 || frame.pointCount > 0);
	constants.shadowStrength = mShadowStrength;
	constants.shadowEnabled = mFrameEnabled ? 1 : 0;
	// 無効時も更新し、前フレームのライトや影を参照し続けることを防ぐ。
	context->UpdateSubresource(mShadowSceneBuffer.Get(), 0, nullptr, &constants, 0, 0);
}

/**
 * @brief スポット配列の一枚を描画先にする
 * @param slice 影番号
 * @param pass 描画とカリングの情報
 * @return 開始結果
 */
bool ShadowRenderer::BeginSpotPass(int slice, const ShadowPassData& pass)
{
	if (slice < 0 || slice >= MAX_SPOT_SHADOWS || !mIsInitialized) return false;
	if (!BeginPass(mSpotMap.dsv[slice].Get(), mSpotMap.resolution, pass)) return false;
	++mSpotCount;
	return true;
}

/**
 * @brief キューブ番号と面番号を配列スライスへ対応させる
 * @param cube 影番号
 * @param face 面番号
 * @param pass 描画とカリングの情報
 * @return 開始結果
 */
bool ShadowRenderer::BeginPointFacePass(int cube, int face, const ShadowPassData& pass)
{
	if (cube < 0 || cube >= MAX_POINT_SHADOWS || face < 0 || face >= POINT_SHADOW_FACES || !mIsInitialized) return false;
	// キューブごとに連続する六面を確保し、SRVのキューブ番号とDSVのスライスを対応させる。
	if (!BeginPass(mPointMap.dsv[cube * POINT_SHADOW_FACES + face].Get(), mPointMap.resolution, pass)) return false;
	if (face == 0) ++mPointCount;
	return true;
}

/**
 * @brief 深度出力先・視錐台・GPU状態を各影Passへ明示的に設定する
 * @param dsv このPassだけが書き込む深度ビュー
 * @param resolution 一辺の解像度
 * @param pass 描画とカリングの情報
 * @return 必要な状態が揃い、開始した場合true
 */
bool ShadowRenderer::BeginPass(ID3D11DepthStencilView* dsv, std::uint32_t resolution, const ShadowPassData& pass)
{
	if (!mIsInitialized || !mFrameEnabled || mPassActive || !dsv) return false;
	ID3D11DeviceContext* context = Renderer::GetDeviceContext();
	if (!context) return false;
	// Scene Passでの読み取りと同じ配列への書き込みが同時に発生しないよう解除する。
	ID3D11ShaderResourceView* nullResources[2] = { nullptr, nullptr };
	context->PSSetShaderResources(ShadowBinding::ShadowMapTextureSlot, 2, nullResources);
	// 同じLightVPをPass内の全Casterで共有し、転置はPassごとに一度だけ行う。
	const auto lightVP = pass.lightViewProjection.Transpose();
	context->UpdateSubresource(mShadowLightBuffer.Get(), 0, nullptr, &lightVP, 0, 0);
	mPassFrustum = pass.worldFrustum;
	// 色出力を使わずShadowMapだけへ深度を記録する。
	context->OMSetRenderTargets(
		0,
		nullptr,
		dsv);

	D3D11_VIEWPORT viewport{};
	viewport.Width = static_cast<float>(resolution);
	viewport.Height = static_cast<float>(resolution);
	viewport.MinDepth = 0.0f;
	viewport.MaxDepth = 1.0f;
	viewport.TopLeftX = 0.0f;
	viewport.TopLeftY = 0.0f;
	context->RSSetViewports(1, &viewport);

	// 前フレームの深度を残すと、その深度が今フレームの遮蔽判定へ混ざるため、
	// Shadow Passごとに全画素を未遮蔽の深度へ戻す。
	context->ClearDepthStencilView(
		dsv,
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
	++mPassCount;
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
		// 各サブセットのDrawIndexedを数え、カリング前後を同じ単位で比較する。
		++mDrawCount;
		context->DrawIndexed
		(
			subset.indexNum,
			subset.indexBase,
			subset.vertexBase
		);
	}
}

/** @brief 深度出力先を外し、同じ配列を後続のScene Passで参照可能にする */
void ShadowRenderer::EndPass()
{
	if (mPassActive)
		Renderer::GetDeviceContext()->OMSetRenderTargets(0, nullptr, nullptr);
	mPassActive = false;
}

/**
 * @brief 影の視錐台外にある境界だけを除外する
 * @param worldBounds ワールドAABB
 * @return 交差する場合true
 */
bool ShadowRenderer::IsVisibleInPass(const DirectX::BoundingBox& worldBounds) const
{
	// 視錐台と境界が接する物体も描画し、面の境界で影が欠落しないようにする。
	return !mPassActive || mPassFrustum.Intersects(worldBounds);
}

/** @brief スポット・ポイントの影配列と比較Sampler、Scene用定数を再設定する */
void ShadowRenderer::BindSceneResources()
{
	ID3D11DeviceContext* context = Renderer::GetDeviceContext();
	if (!context) return;
	ID3D11ShaderResourceView* maps[2] = { mSpotMap.srv.Get(), mPointMap.srv.Get() };
	context->PSSetShaderResources(ShadowBinding::ShadowMapTextureSlot, 2, maps);
	ID3D11SamplerState* sampler = mShadowSampler.Get();
	context->PSSetSamplers(ShadowBinding::ShadowSamplerSlot, 1, &sampler);
	ID3D11Buffer* buffer = mShadowSceneBuffer.Get();
	context->PSSetConstantBuffers(ShadowBinding::SceneLightConstantBufferSlot, 1, &buffer);
}

/** @brief 次フレーム用設定と、現在のフレームで実行した描画統計を表示する */
void ShadowRenderer::DebugWindow()
{
	ImGui::SetNextWindowSize(ImVec2(420.0f, 360.0f), ImGuiCond_Once);
	if (!ImGui::Begin("Shadow Settings"))
	{
		ImGui::End();
		return;
	}
	ImGui::Checkbox("Enable Shadows", &mShadowEnabled);
	ImGui::SliderFloat("Shadow Strength", &mShadowStrength, 0.0f, 1.0f);
	ImGui::SliderInt("Spot Shadow Limit", &mSpotLimit, 0, MAX_SPOT_SHADOWS);
	ImGui::SliderInt("Point Shadow Limit", &mPointLimit, 0, MAX_POINT_SHADOWS);
	const std::uint32_t resolutions[] = {256, 512, 1024, 2048};
	const char* labels[] = {"256 x 256", "512 x 512", "1024 x 1024", "2048 x 2048"};
	for (int kind = 0; kind < 2; ++kind)
	{
		const auto resolution = kind == 0 ? mSpotResolution : mPointResolution;
		int selected = 0;
		for (int i = 0; i < static_cast<int>(std::size(resolutions)); ++i)
			if (resolution == resolutions[i]) selected = i;
		if (ImGui::Combo(kind == 0 ? "Spot Resolution" : "Point Resolution", &selected, labels, static_cast<int>(std::size(labels))))
			SetResolution(resolutions[selected], kind == 1);
	}
	ImGui::Text("Shadow lights: Spot %d / Point %d", mSpotCount, mPointCount);
	ImGui::Text("Render lights: %d / 32, overflow: %d", mRenderLightCount, mOverflowLightCount);
	ImGui::Text("Shadow passes: %u", mPassCount);
	ImGui::Text("Draws before / after culling: %u / %u", mDrawCount + mCulledDrawCount, mDrawCount);
	// R32の全スライス分をMiBへ換算し、解像度によるメモリ増加を確認できるようにする。
	const double memoryMiB = (static_cast<double>(mSpotMap.resolution) * mSpotMap.resolution * MAX_SPOT_SHADOWS +
		static_cast<double>(mPointMap.resolution) * mPointMap.resolution * MAX_POINT_SHADOWS * POINT_SHADOW_FACES) * 4.0 / (1024.0 * 1024.0);
	ImGui::Text("Shadow textures: %.1f MiB", memoryMiB);
	if (mResolutionFailed) ImGui::TextWrapped("Resolution allocation failed; previous resolution retained.");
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

	bufferDesc.ByteWidth = sizeof(DirectX::SimpleMath::Matrix);
	hr = Renderer::GetDevice()->CreateBuffer(
		&bufferDesc,
		nullptr,
		mShadowLightBuffer.GetAddressOf());
	if (FAILED(hr))
	{
		return hr;
	}

	bufferDesc.ByteWidth = sizeof(ShadowSceneConstants);
	hr = Renderer::GetDevice()->CreateBuffer(&bufferDesc, nullptr, mShadowSceneBuffer.GetAddressOf());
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
 * @brief 種類別の深度配列と面ごとのDSVを作成し、全ビュー成功後に差し替える
 * @param resolution 一辺の解像度
 * @param point キューブ配列を作る場合true
 * @return GPUリソースの作成結果
 */
HRESULT ShadowRenderer::CreateShadowMapResources(std::uint32_t resolution, bool point)
{
	if (!IsSupportedResolution(resolution)) return E_INVALIDARG;
	ShadowMapResources resources;
	resources.resolution = resolution;
	D3D11_TEXTURE2D_DESC textureDesc{};
	textureDesc.Width = textureDesc.Height = resolution;
	textureDesc.MipLevels = 1;
	textureDesc.ArraySize = point ? MAX_POINT_SHADOWS * POINT_SHADOW_FACES : MAX_SPOT_SHADOWS;
	// 同じ深度をDSVではD32、SRVではR32として共有するため、本体はTypelessにする。
	textureDesc.Format = DXGI_FORMAT_R32_TYPELESS;
	textureDesc.SampleDesc.Count = 1;
	textureDesc.Usage = D3D11_USAGE_DEFAULT;
	textureDesc.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE;
	textureDesc.MiscFlags = point ? D3D11_RESOURCE_MISC_TEXTURECUBE : 0;
	HRESULT hr = Renderer::GetDevice()->CreateTexture2D(&textureDesc, nullptr, resources.texture.GetAddressOf());
	if (FAILED(hr)) return hr;

	resources.dsv.resize(textureDesc.ArraySize);
	// 各Passが自分の面だけをクリア・描画し、他ライトの深度を上書きしないよう一面ずつビューを作る。
	for (UINT slice = 0; slice < textureDesc.ArraySize; ++slice)
	{
		D3D11_DEPTH_STENCIL_VIEW_DESC dsvDesc{};
		dsvDesc.Format = DXGI_FORMAT_D32_FLOAT;
		dsvDesc.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2DARRAY;
		dsvDesc.Texture2DArray.FirstArraySlice = slice;
		dsvDesc.Texture2DArray.ArraySize = 1;
		hr = Renderer::GetDevice()->CreateDepthStencilView(resources.texture.Get(), &dsvDesc, resources.dsv[slice].GetAddressOf());
		if (FAILED(hr)) return hr;
	}

	D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc{};
	srvDesc.Format = DXGI_FORMAT_R32_FLOAT;
	if (point)
	{
		srvDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURECUBEARRAY;
		srvDesc.TextureCubeArray.MipLevels = 1;
		srvDesc.TextureCubeArray.NumCubes = MAX_POINT_SHADOWS;
	}
	else
	{
		srvDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2DARRAY;
		srvDesc.Texture2DArray.MipLevels = 1;
		srvDesc.Texture2DArray.ArraySize = MAX_SPOT_SHADOWS;
	}
	hr = Renderer::GetDevice()->CreateShaderResourceView(resources.texture.Get(), &srvDesc, resources.srv.GetAddressOf());
	if (FAILED(hr)) return hr;
	// 作成失敗時は旧配列を維持する。新配列は使用する面を各Passの冒頭でクリアする。
	(point ? mPointMap : mSpotMap) = std::move(resources);
	return S_OK;
}

/** @brief 配列が持つ全ビューとテクスチャを解放する */
void ShadowRenderer::ReleaseShadowMapResources()
{
	mSpotMap = ShadowMapResources{};
	mPointMap = ShadowMapResources{};
}

/**
 * @brief 対応解像度を判定する
 * @param resolution 一辺の解像度
 * @return 対応していればtrue
 */
bool ShadowRenderer::IsSupportedResolution(std::uint32_t resolution)
{
	return resolution == 256 || resolution == 512 || resolution == 1024 || resolution == 2048;
}
