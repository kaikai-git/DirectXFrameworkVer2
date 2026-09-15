#pragma once
#include "ColorGrading.h"
#include "Vignette.h"
#include "Shader.h"
#include "VertexBuffer.h"
#include "IndexBuffer.h"

#include <SimpleMath.h>
#include <cstddef>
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
	std::uint32_t postProcessEnabled = 1;
	// 固有設定をHLSLと同じ16バイト境界から配置する。
	float padding[3]{};
	ColorGrading::ColorGradingSettings colorGradingSetting;
	Vignette::VignetteSettings vignette;
};

static_assert(sizeof(PostProcessConstantBuffer) == 64);
static_assert(offsetof(PostProcessConstantBuffer, postProcessEnabled) == 0);
static_assert(alignof(PostProcessConstantBuffer) == 16);
static_assert(offsetof(PostProcessConstantBuffer, colorGradingSetting) == 16);
static_assert(offsetof(PostProcessConstantBuffer, vignette) == 48);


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
	ColorGrading mColorGrading;
	Vignette mVignette;

	// 画面端でテクスチャが繰り返されないようにClampするサンプラー
	Microsoft::WRL::ComPtr<ID3D11SamplerState> mClampSamplerState;
	Microsoft::WRL::ComPtr<ID3D11Buffer> mConstantBuffer;

	bool mInitialized = false;
	bool mEnabled = true;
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
	bool IsEnabled() const { return mEnabled; }
	void SetEnabled(bool isEnabled);
};
