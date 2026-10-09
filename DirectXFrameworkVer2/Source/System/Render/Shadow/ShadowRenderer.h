#pragma once

#include <d3d11.h>
#include <cstdint>
#include <vector>
#include <wrl/client.h>
#include "ShadowTypes.h"

using Microsoft::WRL::ComPtr;

struct SUBSET;

/**
 * @brief ライト視点の深度をShadowMapへ記録するためのRenderer
 *
 * Shadow Passで必要となるShader、InputLayout、ConstantBuffer、各種GPU Stateと、
 * 通常Scene Passから参照するShadowMapをまとめて管理する。Pass開始前の状態を保存・復元せず、
 * 実際の描画処理が必要な状態を明示的に設定できるよう、Shadow専用リソースを保持する。
 */
class ShadowRenderer
{
public:
	/**
	 * @brief Shadow Passで使用するGPUリソースを初期化する
	 * @return 初期化に成功した場合はS_OK、それ以外は失敗したHRESULT
	 */
	HRESULT Initialize();

	/**
	 * @brief ShadowMapの解像度を変更する
	 * @param resolution 設定する一辺の解像度
	 * @return 指定値が対応解像度として受理されたか
	 */
	bool SetResolution(std::uint32_t resolution);

	/**
	 * @brief Shadow Pass用の描画状態を設定し、ShadowMapへの深度書き込みを開始する
	 * @param lightConstants Shadow対象Lightの有効状態、Index、Light View Projection
	 * @return 必要なリソースと有効なShadow Lightが揃い、Passを開始した場合はtrue
	 */
	bool Begin(const ShadowLightConstants& lightConstants);

	/**
	 * @brief Shadow Passの実行状態を終了する
	 */
	void End();

	/**
	 * @brief 通常Scene Passから参照するShadow用リソースを明示的にバインドする
	 *
	 * Shadow Pass終了後も前のPassのGPU状態へ依存しないよう、ShadowMap、比較Sampler、
	 * Shadow対象Lightの定数バッファをScene Passの開始時にまとめて設定する。
	 * @return なし
	 */
	void BindSceneResources();

	/**
	 * @brief Shadow Passの動作設定を操作するデバッグウィンドウを描画する
	 */
	void DebugWindow();

	/**
	 * @brief 指定したワールド行列とSubset範囲でメッシュの深度を描画する
	 * @param world 描画対象のワールド行列
	 * @param subsets インデックス描画範囲の一覧
	 */
	void DrawMesh(
		const DirectX::SimpleMath::Matrix& world,
		const std::vector<SUBSET>& subsets);

	/// 現在のShadowMapの一辺の解像度を返す。
	std::uint32_t GetResolution() const { return mResolution; }
	/// Scene Passから参照するShadowMapのSRVを返す。
	ID3D11ShaderResourceView* GetShadowMapSRV() const { return mShadowMapSRV.Get(); }
	/// Shadow Passの深度出力先となるShadowMapのDSVを返す。
	ID3D11DepthStencilView* GetShadowMapDSV() const { return mShadowMapDSV.Get(); }
	/// ShadowMapを比較サンプリングするSamplerStateを返す。
	ID3D11SamplerState* GetShadowSampler() const { return mShadowSampler.Get(); }
	/// ShadowRendererのGPUリソースが利用可能か返す。
	bool IsInitialized() const { return mIsInitialized; }

private:
	/**
	 * @brief Shadow Passで使用するシェーダー、定数バッファ、描画状態を作成する
	 * @return GPUリソースの作成結果
	 */
	HRESULT CreatePipelineResources();

	/**
	 * @brief 指定した解像度のShadowMapテクスチャとビューを作成する
	 * @param resolution ShadowMapの一辺の解像度
	 * @return GPUリソースの作成結果
	 */
	HRESULT CreateShadowMapResources(std::uint32_t resolution);

	/**
	 * @brief ShadowMapテクスチャとビューを解放する
	 */
	void ReleaseShadowMapResources();

	/**
	 * @brief ShadowMapに対応している解像度か判定する
	 * @param resolution 判定する解像度
	 * @return 対応している場合はtrue、それ以外はfalse
	 */
	static bool IsSupportedResolution(std::uint32_t resolution);

	// ShadowMap本体。DSVで深度を書き込み、SRVで通常描画時に参照する。
	ComPtr<ID3D11Texture2D> mShadowMap;

	// Shadow PassでShadowMapへ深度を書き込むためのView。
	ComPtr<ID3D11DepthStencilView> mShadowMapDSV;

	// 通常Scene PassでShadowMapをPixelShaderから参照するためのView。
	ComPtr<ID3D11ShaderResourceView> mShadowMapSRV;

	// 頂点をライト視点へ変換し、ShadowMap用の深度を生成するVertexShader。
	ComPtr<ID3D11VertexShader> mShadowVertexShader;

	// Shadow PassでVertex3DのPOSITIONだけを読み取るInputLayout。
	ComPtr<ID3D11InputLayout> mShadowInputLayout;

	// オブジェクトごとに異なるWorld MatrixをShadow VertexShaderへ渡すBuffer（b0）。
	ComPtr<ID3D11Buffer> mShadowObjectBuffer;

	// Shadow Pass中で共通して使用するLight View Projection Matrix用のBuffer（b1）。
	ComPtr<ID3D11Buffer> mShadowLightBuffer;

	// 深度の丸め誤差による自己遮蔽を抑えるDepth BiasなどのRasterizer設定。
	ComPtr<ID3D11RasterizerState> mShadowRasterizerState;

	// ShadowMapへ深度を書き込むためのDepthStencil設定。
	ComPtr<ID3D11DepthStencilState> mShadowDepthStencilState;

	// 色出力を行わないShadow Pass用のBlend設定。
	ComPtr<ID3D11BlendState> mShadowBlendState;

	// 通常Scene PassでShadowMapの深度比較を行うためのComparison Sampler。
	ComPtr<ID3D11SamplerState> mShadowSampler;

	// ShadowMapの幅と高さ。対応解像度はSetResolution()で制限する。
	std::uint32_t mResolution = 512;
	// ShadowMap生成とScene Passでの影適用を切り替える。
	bool mShadowEnabled = true;
	// 遮蔽比較の結果をSceneの直接光へ反映する割合。
	float mShadowStrength = 1.0f;
	// 必要なGPUリソースがすべて作成済みかを示す。
	bool mIsInitialized = false;
	// Shadow Pass中の二重Beginを防ぎ、End()で状態を解除する。
	bool mPassActive = false;
};
