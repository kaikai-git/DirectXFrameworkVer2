#pragma once
#include "Shader.h"
#include "VertexBuffer.h"
#include "IndexBuffer.h"

#include <SimpleMath.h>
#include <cstdint>
#include <d3d11.h>
#include <filesystem>
#include <vector>
#include <wrl/client.h>

/**
 * @brief ポストプロセス描画用の頂点
 */
struct PostProcessVertex
{
	DirectX::SimpleMath::Vector3 position;
	DirectX::SimpleMath::Color color;
	DirectX::SimpleMath::Vector2 uv;
};

/**
 * @brief ポストプロセスの設定をPixelShaderへ渡す定数バッファ
 */
struct alignas(16) PostProcessConstantBuffer
{
	std::uint32_t isEnabled = 1;
	float padding[3]{};
};

/**
 * @brief シーンの描画結果へ画面全体の画像処理を適用する
 */
class PostProcess
{
private:
	// 画面全体を覆う四角形
	std::vector<PostProcessVertex> mVertices;
	std::vector<unsigned short> mIndices;

	VertexBuffer<PostProcessVertex> mVertexBuffer;
	IndexBuffer mIndexBuffer;

	// ポストプロセス専用シェーダー
	Shader mShader;

	// 画面端でテクスチャが繰り返されないようにClampするサンプラー
	Microsoft::WRL::ComPtr<ID3D11SamplerState> mClampSamplerState;
	Microsoft::WRL::ComPtr<ID3D11Buffer> mConstantBuffer;

	bool mInitialized = false;
	bool mIsEnabled = true;
	std::filesystem::path mSettingsFilePath{ "assets/Data/Rendering/PostProcessSettings.json" };

	void LoadSettings();
	bool SaveSettings() const;
public:
	/**
	 * @brief 全画面描画に必要なリソースを作成する
	 */
	bool Initialize();

	/**
	 * @brief シーンテクスチャをバックバッファ全体へ描画する
	 * @param sceneShaderResourceView シーン描画結果のSRV
	 */
	void Draw(ID3D11ShaderResourceView* sceneShaderResourceView);

	void DebugWindow();
	bool IsEnabled() const { return mIsEnabled; }
	void SetEnabled(bool isEnabled);
};
