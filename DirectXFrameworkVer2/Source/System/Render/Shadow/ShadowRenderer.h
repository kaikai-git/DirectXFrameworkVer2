#pragma once

#include <d3d11.h>
#include <cstdint>
#include <vector>
#include <wrl/client.h>
#include "ShadowTypes.h"

using Microsoft::WRL::ComPtr;
struct SUBSET;

/**
 * @brief 種類別の影配列と各PassのGPU状態を管理し、全ウィンドウに同じ影を公開する
 *
 * Pass開始前の状態は保存・復元せず、各描画Passが必要な状態を明示的に設定する。
 */
class ShadowRenderer
{
public:
	/**
	 * @brief 影配列と共通GPU状態を初期化する
	 * @return 作成結果
	 */
	HRESULT Initialize();
	/**
	 * @brief 次フレームから使う解像度を設定し、描画中の共有影を差し替えない
	 * @param resolution 一辺の解像度
	 * @param point ポイント影の場合true、スポット影の場合false
	 * @return 対応する解像度の場合true
	 */
	bool SetResolution(std::uint32_t resolution, bool point = false);
	/**
	 * @brief フレームの影定数を更新し、遅延した解像度変更と統計リセットを行う
	 * @param frame このフレームで選択された影とライト数
	 */
	void BeginFrame(const ShadowFrameData& frame);
	/**
	 * @brief スポット用スライスへの記録を開始する
	 * @param slice 影番号
	 * @param pass 描画とカリングの情報
	 * @return 開始できた場合true
	 */
	bool BeginSpotPass(int slice, const ShadowPassData& pass);
	/**
	 * @brief ポイント用キューブの一面への記録を開始する
	 * @param cube 影番号
	 * @param face 面番号
	 * @param pass 描画とカリングの情報
	 * @return 開始できた場合true
	 */
	bool BeginPointFacePass(int cube, int face, const ShadowPassData& pass);
	/** @brief 深度出力を解除し、後続Scene PassのSRV参照を可能にする */
	void EndPass();
	/** @brief Scene Passが前のGPU状態へ依存しないよう、影配列・比較Sampler・b6を設定する */
	void BindSceneResources();
	/** @brief 種類別の設定と、このフレームの影・描画・上限超過数を表示する */
	void DebugWindow();
	/**
	 * @brief ワールド境界と現在の影視錐台を比較する
	 * @param worldBounds ワールドAABB
	 * @return 交差する場合true
	 */
	bool IsVisibleInPass(const DirectX::BoundingBox& worldBounds) const;
	void RecordCulledDraws(std::uint32_t count) { mCulledDrawCount += count; }
	/**
	 * @brief 通常描画と同じワールド行列で深度を描画する
	 * @param world ワールド行列
	 * @param subsets インデックス描画範囲
	 */
	void DrawMesh(const DirectX::SimpleMath::Matrix& world, const std::vector<SUBSET>& subsets);

	int GetSpotLimit() const { return mShadowEnabled ? mSpotLimit : 0; }
	int GetPointLimit() const { return mShadowEnabled ? mPointLimit : 0; }
	/// 次フレームに適用するスポット影の解像度を返す。
	std::uint32_t GetResolution() const { return mSpotResolution; }
	/// Scene Passから参照するスポット影配列のSRVを返す。
	ID3D11ShaderResourceView* GetShadowMapSRV() const { return mSpotMap.srv.Get(); }
	/// ShadowMapを比較サンプリングするSamplerStateを返す。
	ID3D11SamplerState* GetShadowSampler() const { return mShadowSampler.Get(); }
	/// ShadowRendererのGPUリソースが利用可能か返す。
	bool IsInitialized() const { return mIsInitialized; }
	std::uint32_t GetPassCount() const { return mPassCount; }
	std::uint32_t GetDrawCount() const { return mDrawCount; }
	std::uint32_t GetCulledDrawCount() const { return mCulledDrawCount; }

private:
	// DSVは各スライスへの書き込み、SRVはScene Passからの配列参照に使う。
	struct ShadowMapResources
	{
		ComPtr<ID3D11Texture2D> texture;
		std::vector<ComPtr<ID3D11DepthStencilView>> dsv;
		ComPtr<ID3D11ShaderResourceView> srv;
		std::uint32_t resolution = 0;
	};
	/**
	 * @brief 共通シェーダー・定数バッファ・GPU状態を作成する
	 * @return 作成結果
	 */
	HRESULT CreatePipelineResources();
	/**
	 * @brief 新しい影配列を作成し、成功時だけ既存配列と入れ替える
	 * @param resolution 一辺の解像度
	 * @param point キューブ配列ならtrue
	 * @return 作成結果
	 */
	HRESULT CreateShadowMapResources(std::uint32_t resolution, bool point);
	/** @brief 影配列のテクスチャとビューを解放する */
	void ReleaseShadowMapResources();
	/**
	 * @brief 対応解像度を判定する
	 * @param resolution 一辺の解像度
	 * @return 対応していればtrue
	 */
	static bool IsSupportedResolution(std::uint32_t resolution);
	/**
	 * @brief 各影Passに共通の描画状態を設定する
	 * @param dsv 書き込み先
	 * @param resolution 一辺の解像度
	 * @param pass 描画とカリングの情報
	 * @return 開始できた場合true
	 */
	bool BeginPass(ID3D11DepthStencilView* dsv, std::uint32_t resolution, const ShadowPassData& pass);

	ShadowMapResources mSpotMap;
	ShadowMapResources mPointMap;
	// 頂点をライト視点へ変換し、Vertex3DのPOSITIONだけで深度を生成する。
	ComPtr<ID3D11VertexShader> mShadowVertexShader;
	ComPtr<ID3D11InputLayout> mShadowInputLayout;
	// World（VS b0）はオブジェクトごと、LightVP（VS b1）はPassごと、Scene定数（PS b6）はフレームごとに更新する。
	ComPtr<ID3D11Buffer> mShadowObjectBuffer;
	ComPtr<ID3D11Buffer> mShadowLightBuffer;
	ComPtr<ID3D11Buffer> mShadowSceneBuffer;
	// 深度の丸め誤差による自己遮蔽を抑えるDepth BiasなどのRasterizer設定。
	ComPtr<ID3D11RasterizerState> mShadowRasterizerState;
	// 深度のみを書き込み、色出力を無効にするShadow Pass用の状態。
	ComPtr<ID3D11DepthStencilState> mShadowDepthStencilState;
	ComPtr<ID3D11BlendState> mShadowBlendState;
	// 通常Scene PassでShadowMapの深度比較を行うためのComparison Sampler。
	ComPtr<ID3D11SamplerState> mShadowSampler;
	DirectX::BoundingFrustum mPassFrustum{};
	std::uint32_t mSpotResolution = 512;
	std::uint32_t mPointResolution = 256;
	// 次フレームのShadowMap生成とScene Passでの影適用を切り替える。
	bool mShadowEnabled = true;
	// 遮蔽比較の結果をSceneの直接光へ反映する割合。
	float mShadowStrength = 1.0f;
	int mSpotLimit = MAX_SPOT_SHADOWS;
	int mPointLimit = MAX_POINT_SHADOWS;
	// 必要なGPUリソースがすべて作成済みかを示す。
	bool mIsInitialized = false;
	// UI編集後も、そのフレームで確定した影の状態は各ウィンドウで共有する。
	bool mFrameEnabled = false;
	// Shadow Pass中の二重開始を防ぎ、EndPassで解除する。
	bool mPassActive = false;
	bool mResolutionFailed = false;
	int mSpotCount = 0;
	int mPointCount = 0;
	int mRenderLightCount = 0;
	int mOverflowLightCount = 0;
	std::uint32_t mPassCount = 0;
	std::uint32_t mDrawCount = 0;
	std::uint32_t mCulledDrawCount = 0;
};
