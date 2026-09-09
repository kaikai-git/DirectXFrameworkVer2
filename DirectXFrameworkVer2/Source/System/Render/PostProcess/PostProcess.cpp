#include "PostProcess.h"
#include "Renderer.h"
#include "imgui.h"
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>
#include <system_error>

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

	if (FAILED(mShader.Create(
		"Shader/PostProcessVertexShader.hlsl",
		"Shader/PostProcessPixelShader.hlsl",
		InputElementType::SPRITE)))
	{
		return false;
	}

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

	LoadSettings();
	mInitialized = true;
	return true;
}

/**
 * @brief 保存済みのポストプロセス設定を読み込む
 */
void PostProcess::LoadSettings()
{
	if (mSettingsFilePath.empty() || !std::filesystem::exists(mSettingsFilePath))
	{
		return;
	}

	try
	{
		std::ifstream file(mSettingsFilePath);
		if (!file)
		{
			std::cerr << "Failed to open post-process settings file." << std::endl;
			return;
		}

		nlohmann::json root;
		file >> root;
		mIsEnabled = root.value("Enabled", mIsEnabled);
	}
	catch (const std::exception& exception)
	{
		std::cerr << "Failed to load post-process settings: "
			<< exception.what() << std::endl;
	}
}

/**
 * @brief ポストプロセスのオン・オフをファイルへ保存する
 *
 * @return 保存に成功した場合はtrue
 */
bool PostProcess::SaveSettings() const
{
	if (mSettingsFilePath.empty())
	{
		return false;
	}

	std::error_code errorCode;
	if (!mSettingsFilePath.parent_path().empty())
	{
		std::filesystem::create_directories(mSettingsFilePath.parent_path(), errorCode);
		if (errorCode)
		{
			std::cerr << "Failed to create post-process settings directory: "
				<< errorCode.message() << std::endl;
			return false;
		}
	}

	nlohmann::json root;
	root["Version"] = 1;
	root["Enabled"] = mIsEnabled;

	std::ofstream file(mSettingsFilePath);
	if (!file)
	{
		std::cerr << "Failed to open post-process settings file for writing: "
			<< mSettingsFilePath << std::endl;
		return false;
	}

	file << root.dump(4);
	return static_cast<bool>(file);
}

void PostProcess::SetEnabled(bool isEnabled)
{
	if (mIsEnabled == isEnabled)
	{
		return;
	}

	mIsEnabled = isEnabled;
	SaveSettings();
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

	bool isEnabled = mIsEnabled;
	if (ImGui::Checkbox("Enable Post Process", &isEnabled))
	{
		SetEnabled(isEnabled);
	}


	ImGui::End();
}
