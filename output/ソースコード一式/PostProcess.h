#pragma once
#include "ColorGrading.h"
#include "Vignette.h"
#include "VHS.h"
#include "Shader.h"
#include "VertexBuffer.h"
#include "IndexBuffer.h"

#include <SimpleMath.h>
#include <chrono>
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
 * @brief 演出から渡される視界ぼかしをPixelShaderへ渡す設定
 *
 * 保存対象のポストプロセス設定とは別に、ScreenEffectStateの値を毎フレーム詰め直す。
 */
struct alignas(16) VisionBlurSettings
{
	float strength = 0.0f;			// 0で無効、1で最大のぼかし
	float maxRadiusPixels = 0.0f;	// 強さ1のときに画面端で周囲を参照する半径（1080p換算のピクセル）
	float padding[2]{};				// HLSLの定数バッファと同じ16バイト単位にそろえる
};

/**
 * @brief 被ダメージを表す色付きビネットをPixelShaderへ渡す設定
 *
 * 視界ぼかしと同じく保存しない演出用の値なので、ScreenEffectStateの値を毎フレーム詰め直す。
 */
struct alignas(16) DamageVignetteSettings
{
	DirectX::SimpleMath::Vector3 color{};	// 画面端へ近づける色
	float intensity = 0.0f;					// 0で無効。HLSLのfloat3の直後に詰まる位置へ置く
	float radius = 0.0f;					// 色が付き始める画面中央からの距離。負の値で中央まで色が付く
	float smoothness = 0.0f;				// 色が付き始めてから最大になるまでの距離の幅
	float padding[2]{};						// HLSLの定数バッファと同じ16バイト単位にそろえる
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
	VHS::VHSSettings vhs;
	VisionBlurSettings visionBlur;
	DamageVignetteSettings damageVignette;
};

static_assert(sizeof(PostProcessConstantBuffer) == 160);
static_assert(offsetof(PostProcessConstantBuffer, postProcessEnabled) == 0);
static_assert(alignof(PostProcessConstantBuffer) == 16);
static_assert(offsetof(PostProcessConstantBuffer, colorGradingSetting) == 16);
static_assert(offsetof(PostProcessConstantBuffer, vignette) == 48);
static_assert(offsetof(PostProcessConstantBuffer, vhs) == 80);
static_assert(offsetof(PostProcessConstantBuffer, visionBlur) == 112);
static_assert(sizeof(VHS::VHSSettings) == 32);
static_assert(alignof(VHS::VHSSettings) == 16);
static_assert(sizeof(VisionBlurSettings) == 16);
static_assert(offsetof(PostProcessConstantBuffer, damageVignette) == 128);
static_assert(sizeof(DamageVignetteSettings) == 32);
static_assert(offsetof(DamageVignetteSettings, intensity) == 12);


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
	VHS mVHS;

	// 画面端でテクスチャが繰り返されないようにClampするサンプラー
	Microsoft::WRL::ComPtr<ID3D11SamplerState> mClampSamplerState;
	Microsoft::WRL::ComPtr<ID3D11Buffer> mConstantBuffer;

	bool mInitialized = false;
	bool mEnabled = true;
	std::chrono::steady_clock::time_point mAnimationStartTime = std::chrono::steady_clock::now();
	std::filesystem::path mSettingsFilePath{ "assets/Data/Rendering/PostProcessSettings.json" };

	void LoadSettings();
	bool SaveSettings() const;
public:
	/**
	 * @brief 全画面描画に必要なリソースを作成する
	 */
	bool Init();

	/**
	 * @brief シーンテクスチャをバックバッファへ転送し、指定時だけ画像効果を適用する
	 * @param sceneShaderResourceView シーン描画結果のSRV
	 * @param applyEffects 呼び出し元が画像効果を許可する場合true
	 */
	void Draw(ID3D11ShaderResourceView* sceneShaderResourceView, bool applyEffects);

	void DebugWindow();
	bool IsEnabled() const { return mEnabled; }
	void SetEnabled(bool isEnabled);
};
