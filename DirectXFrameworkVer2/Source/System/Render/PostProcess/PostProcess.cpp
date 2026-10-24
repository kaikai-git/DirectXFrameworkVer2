#include "PostProcess.h"
#include "Renderer.h"
#include "ScreenEffectState.h"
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
		"Shader/PostProcess/PostProcessVertexShader.hlsl",
		"Shader/PostProcess/PostProcessPixelShader.hlsl",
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
 * @brief 共通設定を読み込み、固有設定の復元を各設定クラスへ委譲する
 */
void PostProcess::LoadSettings()
{
	if (mSettingsFilePath.empty() || !std::filesystem::exists(mSettingsFilePath))
	{
		return;
	}

	
	std::ifstream file(mSettingsFilePath);
	if (!file)
	{
		std::cerr << "Failed to open post-process settings file." << std::endl;
		return;
	}

	nlohmann::json root;
	file >> root;
	mEnabled = root.value("Enabled", mEnabled);

	// ColorGradingの設定を復元する
	mColorGrading.LoadSetting(root);
	mVignette.LoadSetting(root);
	mVHS.LoadSetting(root);
	
}

/**
 * @brief 各設定クラスが作成したJSONと共通設定を一つのファイルへ保存する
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
	root["Version"] = 2;
	root["Enabled"] = mEnabled;

	// ColorGradingの設定を保存する
	mColorGrading.SaveSetting(root);
	mVignette.SaveSetting(root);
	mVHS.SaveSetting(root);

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

/**
 * @brief ポストプロセス全体の有効状態を更新して保存する
 * @param isEnabled ポストプロセス全体を有効にするかどうか
 */
void PostProcess::SetEnabled(bool isEnabled)
{
	if (mEnabled == isEnabled)
	{
		return;
	}

	mEnabled = isEnabled;
	SaveSettings();
}

void PostProcess::Draw(ID3D11ShaderResourceView* sceneShaderResourceView, bool applyEffects)
{
	if (!mInitialized || !sceneShaderResourceView)
	{
		return;
	}

	ID3D11DeviceContext* deviceContext = Renderer::GetDeviceContext();

	PostProcessConstantBuffer constantBuffer{};
	// SceneViewでもSceneテクスチャは必ず転送し、画像効果だけをウィンドウ種別で切り替える。
	constantBuffer.postProcessEnabled = (mEnabled && applyEffects) ? 1u : 0u;
	constantBuffer.colorGradingSetting = mColorGrading.GetSetting();
	constantBuffer.vignette = mVignette.GetSetting();

	VHS::VHSSettings vhsSettings = mVHS.GetSetting();
	vhsSettings.time = std::chrono::duration<float>(std::chrono::steady_clock::now() - mAnimationStartTime).count();
	constantBuffer.vhs = vhsSettings;

	// 視界ぼかしはプレイヤーの見え方を表す演出なので、ゲーム画面だけに適用してSceneViewの確認を妨げない。
	// 画質設定の一括無効とは独立させ、ポストプロセスを切っていても演出の見え方は変えない。
	if (applyEffects)
	{
		constantBuffer.visionBlur.strength = ScreenEffectState::GetVisionBlurStrength();
		constantBuffer.visionBlur.maxRadiusPixels = ScreenEffectState::GetVisionBlurRadiusPixels();
	}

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
/**
 * @brief ImGuiからポストプロセス全体と個別エフェクトの設定を編集する
 */
void PostProcess::DebugWindow()
{
	ImGui::SetNextWindowSize(ImVec2(420.0f, 600.0f), ImGuiCond_Once);

	if (!ImGui::Begin("PostProcess"))
	{
		ImGui::End();
		return;
	}

	ImGui::SeparatorText("Post Process");
	bool postProcessEnabled = mEnabled;
	if (ImGui::Checkbox("Enabled##PostProcess", &postProcessEnabled))
	{
		SetEnabled(postProcessEnabled);
	}

	//カラーグレーディング設定
	ImGui::SeparatorText("Color Grading");
	mColorGrading.DrawImGui();

	ImGui::SeparatorText("Vignette");
	mVignette.DrawImGui();

	ImGui::SeparatorText("VHS");
	mVHS.DrawImGui();

	ImGui::Separator();
	if (ImGui::Button("Save"))
	{
		SaveSettings();
	}
	ImGui::SameLine();
	if (ImGui::Button("Load"))
	{
		LoadSettings();
	}

	ImGui::End();
}
