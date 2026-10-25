#pragma once
#define _CRT_SECURE_NO_WARNINGS

#include	<d3d11.h>
#include	<d3dcompiler.h>
#include	<DirectXMath.h>
#include	<SimpleMath.h>
#include "Light/LightType.h"
#include	<memory>
#include <vector>

//外部ライブラリ
#pragma comment(lib,"directxtk.lib")
#pragma comment(lib,"d3d11.lib")
#pragma comment(lib,"d3dcompiler.lib")

//Direct3D解放の簡略化マクロ
#define SAFE_RELEASE(p){if(NULL != p){p->Release(); p = NULL;}}

// ブレンドステート
enum EBlendState 
{
	BS_NONE = 0,							// 半透明合成無し
	BS_ALPHABLEND,							// 半透明合成
	BS_ADDITIVE,							// 加算合成
	BS_SUBTRACTION,							// 減算合成
	BS_PREMULTIPLIED_ALPHA,					// 乗算済みアルファ合成（Direct2D文字テクスチャ用）
	MAX_BLENDSTATE
};


enum class DepthState
{
	ReadWrite,	//前後関係を判定し、描画したピクセルの深度値も書き込む(通常の3Dオブジェクトに使用)
	ReadOnly,	//前後関係を判定、新しい深度値は書き込まない(敵の視野範囲やレイなど、壁との前後関係を維持したいデバッグ描画用)
	Disabled,	//深度による前後関係を判定せず、深度値も書き込まない 描画順だけで前後関係決定(UIやポストプロセスに使用)
	MAX
};


class PostProcess;
class OutlineRenderer;
class ShadowRenderer;
struct SUBSET;

class Renderer
{

private:
	std::unique_ptr<PostProcess> mPostProcess;
	uint32_t width = 0;
	uint32_t height = 0;

	static D3D_FEATURE_LEVEL       m_FeatureLevel;	//GPUがどの世代か、どこまで出来るかを判断
	static ID3D11Device* m_pDevice;					//デバイス リソース作成に必要
	static ID3D11DeviceContext* m_pDeviceContext;	//コンテキスト　GPUへの命令を貯めこみ稼働させる

	IDXGISwapChain* m_pSwapChain = nullptr;					//スワップチェイン	描画した画像を実際の画面に反映させる
	ID3D11DepthStencilView* m_pDepthStencilView = nullptr;	//デプスステンシルビュー　深度ステンシルテスト中に深度バッファにアクセスするためのインタフェイス


	//レンダーターゲットビュー　描画結果を書き込む先となるメモリ領域を定義
	ID3D11RenderTargetView* m_pBackBufferRenderTargetView = nullptr; 	// スワップチェーンが持つ、ウィンドウへ表示する最終的な描画先
	ID3D11Texture2D* m_pSceneTexture = nullptr;							// ポストプロセス前のシーン描画結果
	ID3D11RenderTargetView* m_pSceneRenderTargetView = nullptr;			// シーンをm_pSceneTextureへ描画するためのビュー
	ID3D11ShaderResourceView* m_pSceneShaderResourceView = nullptr;		// m_pSceneTextureをPixelShaderから読み取るためのビュー



	//後でカメラ側に持たせるかも
	ID3D11Buffer* m_pWorldBuffer;					//ワールド行列のバッファ
	ID3D11Buffer* m_pViewBuffer;					//ビュー行列のバッファ
	ID3D11Buffer* m_pProjectionBuffer;				//プロジェクション行列のバッファ
	ID3D11Buffer* m_pUIScreenConstantBuffer = nullptr;		//UI用の定数バッファ
	DirectX::SimpleMath::Matrix m_ViewMatrix = DirectX::SimpleMath::Matrix::Identity;	//このウィンドウへ最後に設定したビュー行列（転置前）

	static ID3D11DepthStencilState* m_pDepthStates[static_cast<int>(DepthState::MAX)];	//デプスステンシルステート

	static ID3D11BlendState* m_pBlendState[MAX_BLENDSTATE]; // ブレンド ステート ピクセルシェーダーからの出力を、すでにレンダーターゲットにある色とどのように混ぜ合わせるか
	static ID3D11BlendState* m_pBlendStateATC;				 // Alpha To Coverage（MSAA用半透明）らしい


	static ID3D11RasterizerState* m_pRasterizerSolid;
	static ID3D11RasterizerState* m_pRasterizerSolidNoCull;	//板ポリゴンを頂点の並び順に関係なく描くための両面描画
	static ID3D11RasterizerState* m_pRasterizerWireframe;
	static std::unique_ptr<OutlineRenderer> mOutlineRenderer; // 全ウィンドウ・全モデルで共有
	static std::unique_ptr<ShadowRenderer> mShadowRenderer; // 全ウィンドウで共有するShadow資源

	ID3D11Buffer* m_pLightConstantBuffer = nullptr;						//ライトの定数バッファ


	HRESULT CreateOffscreenResources(uint32_t width, uint32_t height);
	static HRESULT InitTextRendering(); // 共通のDirect2D・DirectWrite基盤を初期化

public:
	Renderer();
	~Renderer();

	static HRESULT InitDevice();	// 全体開始時
	HRESULT InitWIndow(uint32_t width, uint32_t height, HWND hWnd);
	// ウィンドウ単位
	void UninitWindow();       // ウィンドウ単位
	static void UninitDevice();// 全体終了時

	HRESULT CreateRenderAndDepethResources(uint32_t width, uint32_t height);

	/**
	 * @brief 通常Scene Passで共通して必要な描画状態を明示的に設定する
	 *
	 * Shadow Passなど直前のPassが残したGPU状態に依存しないよう、描画先、Viewport、
	 * 固定機能State、Scene共通のConstantBufferとShadowリソースをここで設定する。
	 * @return なし
	 */
	void BeginScenePass();		
	void DrawEnd();

	/**
	 * @brief クライアント寸法に合わせてSwapChainと画面サイズ依存の描画先を作り直す
	 * @param width 新しいクライアント領域の幅
	 * @param height 新しいクライアント領域の高さ
	 * @return 再生成に成功した場合はS_OK
	 */
	HRESULT ResizeWindow(int width, int height);


	static void SetATCEnable(bool Enable);


    void SetWorldViewProjection2D();
    void SetWorldMatrix(DirectX::SimpleMath::Matrix* WorldMatrix);


    void SetViewMatrix(DirectX::SimpleMath::Matrix* ViewMatrix);
    void SetProjectionMatrix(DirectX::SimpleMath::Matrix* ProjectionMatrix);
	/**
	 * @brief このウィンドウへ最後に設定したビュー行列を返す
	 * @return 転置前のビュー行列。ビルボードをこのウィンドウのカメラへ向けるために使う
	 */
	const DirectX::SimpleMath::Matrix& GetViewMatrix() const { return m_ViewMatrix; }

	void SetLightData(const LightConstantBuffer& lightBuffer);

	/**
	 * @brief Sceneテクスチャをバックバッファへ転送し、必要に応じてポストプロセスを適用する
	 * @param applyEffects ポストプロセス効果を適用する場合true。falseでも画面転送は行う
	 */
	void ApplyPostProcess(bool applyEffects);
	void DrawPostProcessDebugWindow();

	/**
	 * @brief ポストプロセス後のバックバッファへ、ワールド空間に置くUIを描画する状態にする
	 *
	 * ColorGradingなどで色が変わらないようポストプロセス後に描く。
	 * 遮蔽は描画する側がRaycastなどで判定する前提とし、深度テストは行わず常に手前に描く。
	 */
	void BeginWorldUIPass();
	/** @brief 不透明物体の深度を読み、深度を書かず両面を描く状態へ切り替える */
	void BeginTransparentPass();
	/** @brief 半透明描画の状態をScene Pass既定の深度・合成・裏面除去へ戻す */
	void EndTransparentPass();
	/**
	 * @brief World UI Passで変更したラスタライザ設定を通常の状態へ戻す
	 */
	void EndWorldUIPass();
	void BeginDrawDebugPass();			//デバッグ描画用にパス切り替え
	void BeginUIPass();					//UI描画用にパス切り替え


	static ID3D11Device* GetDevice(void) { return m_pDevice; }
	static ID3D11DeviceContext* GetDeviceContext(void) { return m_pDeviceContext; }
	static ShadowRenderer* GetShadowRenderer(void) { return mShadowRenderer.get(); }

	static HRESULT CompileShader(const char* szFileName, LPCSTR szEntryPoint, LPCSTR szShaderModel, void** ppShaderObject, int* pShaderObjectSize);
	static void SetDepthState(DepthState state);
	// 通常描画直後の頂点・インデックス・WVPを再利用する。変更したGPU状態は復元する。
	void DrawMeshOutline(const std::vector<SUBSET>& subsets, float width,
		const DirectX::SimpleMath::Color& color);
	static HRESULT CreateVertexShader(ID3D11VertexShader** ppVertexShader, ID3D11InputLayout** ppVertexLayout, D3D11_INPUT_ELEMENT_DESC* pLayout, unsigned int numElements, const char* szFileName);
	static HRESULT CreatePixelShader(ID3D11PixelShader** PixelShader, const char* FileName);

	static bool CreateVertexBuffer(unsigned int stride, unsigned int vertexnum, void* vertexdata, ID3D11Buffer** pVertexBuffer);
	static bool CreateIndexBuffer(unsigned int stride, unsigned int indexnum, void* indexdata, ID3D11Buffer** pIndexBuffer);
	static bool CreateVertexBufferWrite(unsigned int stride, unsigned int vertexnum, void* vertexdata, ID3D11Buffer** pVertexBuffer);

	static bool CreateConstantBuffer(unsigned int bytesize, ID3D11Buffer** pConstantBuffer);

	//=============================================================================
	// ブレンド ステート設定
	//=============================================================================
	static void SetBlendState(int nBlendState)
	{
		if (nBlendState >= 0 && nBlendState < MAX_BLENDSTATE) {
			float blendFactor[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
			m_pDeviceContext->OMSetBlendState(m_pBlendState[nBlendState], blendFactor, 0xffffffff);
		}
	}

	// 幅を取得
	uint32_t GetWidth() const { return width; }
	// 高さを取得
	uint32_t GetHeight() const { return height; }
};

