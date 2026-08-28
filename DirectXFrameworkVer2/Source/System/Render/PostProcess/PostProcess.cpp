#include "PostProcess.h"
#include "Renderer.h"
#include "imgui.h"
bool PostProcess::Initialize()
{
	// 既に初期化済みなら作り直さない
	if (mInitialized)
	{
		return true;
	}

	// NDC座標で画面全体を覆う四角形を作成する
	mVertices =
	{
		{
			DirectX::SimpleMath::Vector3(-1.0f, -1.0f, 0.0f),
			DirectX::SimpleMath::Color(1.0f, 1.0f, 1.0f, 1.0f),
			DirectX::SimpleMath::Vector2(0.0f, 1.0f)
		},
		{
			DirectX::SimpleMath::Vector3(-1.0f, 1.0f, 0.0f),
			DirectX::SimpleMath::Color(1.0f, 1.0f, 1.0f, 1.0f),
			DirectX::SimpleMath::Vector2(0.0f, 0.0f)
		},
		{
			DirectX::SimpleMath::Vector3(1.0f, -1.0f, 0.0f),
			DirectX::SimpleMath::Color(1.0f, 1.0f, 1.0f, 1.0f),
			DirectX::SimpleMath::Vector2(1.0f, 1.0f)
		},
		{
			DirectX::SimpleMath::Vector3(1.0f, 1.0f, 0.0f),
			DirectX::SimpleMath::Color(1.0f, 1.0f, 1.0f, 1.0f),
			DirectX::SimpleMath::Vector2(1.0f, 0.0f)
		}
	};

	// TriangleStripで四角形にする
	mIndices = { 0, 1, 2, 3 };

	mVertexBuffer.Create(mVertices);
	mIndexBuffer.Create(mIndices);

	mShader.Create(
		"Shader/PostProcessVertexShader.hlsl",
		"Shader/PostProcessPixelShader.hlsl",
		InputElementType::SPRITE);

	//GPUに送る定数バッファを作成
	if (!Renderer::CreateConstantBuffer(sizeof(PostProcessConstantBuffer),mConstantBuffer.GetAddressOf()))
	{
		return false;
	}

	// ポストプロセス用のClampサンプラーを作成
	D3D11_SAMPLER_DESC samplerDesc{};
	samplerDesc.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
	samplerDesc.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
	samplerDesc.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
	samplerDesc.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
	samplerDesc.ComparisonFunc = D3D11_COMPARISON_NEVER;
	samplerDesc.MinLOD = 0.0f;
	samplerDesc.MaxLOD = D3D11_FLOAT32_MAX;

	const HRESULT result = Renderer::GetDevice()->CreateSamplerState(
		&samplerDesc,
		mClampSamplerState.GetAddressOf());

	if (FAILED(result))
	{
		return false;
	}

	mInitialized = true;
	return true;
}

void PostProcess::Draw(ID3D11ShaderResourceView* sceneShaderResourceView)
{
	if (!mInitialized || !sceneShaderResourceView)
	{
		return;
	}

	ID3D11DeviceContext* deviceContext = Renderer::GetDeviceContext();

	PostProcessConstantBuffer constantBuffer{};
	constantBuffer.isEnabled = mIsEnabled ? 1u : 0u;

	//CPU側の値をGPU上の定数バッファへ転送
	deviceContext->UpdateSubresource(
		mConstantBuffer.Get(),
		0,
		nullptr,
		&constantBuffer,
		0,
		0);

	ID3D11Buffer* postProcessConstantBuffer = mConstantBuffer.Get();
	deviceContext->PSSetConstantBuffers(5, 1, &postProcessConstantBuffer);

	// Rendererが通常描画で使用しているサンプラーを退避する。
	// ポストプロセス用のCLAMP設定を後続のモデル描画へ残さないために必要。
	Microsoft::WRL::ComPtr<ID3D11SamplerState> previousSamplerState;
	deviceContext->PSGetSamplers(0,1,previousSamplerState.GetAddressOf());

	// シーンの描画結果をPixelShaderのt0へ渡す
	deviceContext->PSSetShaderResources(0,1,&sceneShaderResourceView);

	ID3D11SamplerState* samplerState = mClampSamplerState.Get();
	deviceContext->PSSetSamplers(0, 1, &samplerState);

	mShader.SetGPU();
	mVertexBuffer.SetGPU();
	mIndexBuffer.SetGPU();

	deviceContext->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);

	deviceContext->DrawIndexed(
		static_cast<UINT>(mIndices.size()),
		0,
		0);

	// 次のフレームで同じテクスチャをRTVとして使えるように解除する
	ID3D11ShaderResourceView* nullShaderResourceView = nullptr;
	deviceContext->PSSetShaderResources(0, 1, &nullShaderResourceView);

	// ポストプロセス前に使用していたサンプラーへ戻す。
	ID3D11SamplerState* previousSampler = previousSamplerState.Get();
	deviceContext->PSSetSamplers(0, 1, &previousSampler);
}


void PostProcess::DebugWindow()
{
	ImGui::SetNextWindowSize(ImVec2(300.0f, 100.0f), ImGuiCond_Once);

	if (!ImGui::Begin("PostProcess"))
	{
		ImGui::End();
		return;
	}

	ImGui::Checkbox("Enable Post Process", &mIsEnabled);


	ImGui::End();
}
