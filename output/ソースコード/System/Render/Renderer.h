#pragma once
#define _CRT_SECURE_NO_WARNINGS

#include	<d3d11.h>
#include	<d3dcompiler.h>
#include	<DirectXMath.h>
#include	<SimpleMath.h>
#include "Light/LightType.h"
#include "RenderViewFilter.h"
#include "Property/EnumUtility.h"
#include	<cassert>
#include	<memory>
#include <string>
#include <thread>
#include <vector>

//外部ライブラリ
#pragma comment(lib,"directxtk.lib")
#pragma comment(lib,"d3d11.lib")
#pragma comment(lib,"d3dcompiler.lib")

//Direct3D解放の簡略化マクロ
#define SAFE_RELEASE(p){if(NULL != p){p->Release(); p = NULL;}}

// ブレンドステート
enum class BlendState
{
	None = 0,							// 半透明合成無し
	AlphaBlend,							// 半透明合成
	Additive,							// 加算合成
	Subtraction,							// 減算合成
	PremultipliedAlpha,					// 乗算済みアルファ合成（Direct2D文字テクスチャ用）
};


enum class DepthState
{
	ReadWrite,	//前後関係を判定し、描画したピクセルの深度値も書き込む(通常の3Dオブジェクトに使用)
	ReadOnly,	//前後関係を判定、新しい深度値は書き込まない(敵の視野範囲やレイなど、壁との前後関係を維持したいデバッグ描画用)
	Disabled,	//深度による前後関係を判定せず、深度値も書き込まない 描画順だけで前後関係決定(UIやポストプロセスに使用)
};


class PostProcess;
class OutlineRenderer;
class ShadowRenderer;
struct Subset;

class Renderer
{

private:
	std::unique_ptr<PostProcess> mPostProcess;
	uint32_t mWidth = 0;
	uint32_t mHeight = 0;
	RenderViewFilter mViewFilter;	//このウィンドウでだけ描画から外すGameObjectの階層

	static D3D_FEATURE_LEVEL       sFeatureLevel;	//GPUがどの世代か、どこまで出来るかを判断
	static ID3D11Device* sDevice;					//デバイス リソース作成に必要
	static std::string sGPUName;
	static ID3D11DeviceContext* sDeviceContext;	//コンテキスト　GPUへの命令を貯めこみ稼働させる
	static std::thread::id sDeviceContextThreadId;	//コンテキストを作成したスレッド。コンテキストはこのスレッドだけが使ってよい

	IDXGISwapChain* mSwapChain = nullptr;					//スワップチェイン	描画した画像を実際の画面に反映させる
	ID3D11DepthStencilView* mDepthStencilView = nullptr;	//デプスステンシルビュー　深度ステンシルテスト中に深度バッファにアクセスするためのインタフェイス


	//レンダーターゲットビュー　描画結果を書き込む先となるメモリ領域を定義
	ID3D11RenderTargetView* mBackBufferRenderTargetView = nullptr; 	// スワップチェーンが持つ、ウィンドウへ表示する最終的な描画先
	ID3D11Texture2D* mSceneTexture = nullptr;							// ポストプロセス前のシーン描画結果
	ID3D11RenderTargetView* mSceneRenderTargetView = nullptr;			// シーンをmSceneTextureへ描画するためのビュー
	ID3D11ShaderResourceView* mSceneShaderResourceView = nullptr;		// mSceneTextureをPixelShaderから読み取るためのビュー
	ID3D11Texture2D* mSceneColorCopyTexture = nullptr;					// ガラス越しの景色として読むシーンのコピー ガラスが見えるまで作らない
	ID3D11ShaderResourceView* mSceneColorCopyView = nullptr;			// mSceneColorCopyTextureをぼかしながら読むためのビュー
	bool mHasSceneColorCopy = false;									// 今回のScene Passでコピー済みか



	//後でカメラ側に持たせるかも
	ID3D11Buffer* mWorldBuffer;					//ワールド行列のバッファ
	ID3D11Buffer* mViewBuffer;					//ビュー行列のバッファ
	ID3D11Buffer* mProjectionBuffer;				//プロジェクション行列のバッファ
	ID3D11Buffer* mUIScreenConstantBuffer = nullptr;		//UI用の定数バッファ
	DirectX::SimpleMath::Matrix mViewMatrix = DirectX::SimpleMath::Matrix::Identity;	//このウィンドウへ最後に設定したビュー行列（転置前）
	DirectX::SimpleMath::Matrix mProjectionMatrix = DirectX::SimpleMath::Matrix::Identity;	//このウィンドウへ最後に設定した投影行列（転置前）

	static ID3D11DepthStencilState* sDepthStates[static_cast<int>(EnumUtility::GetCount<DepthState>())];	//デプスステンシルステート

	static ID3D11BlendState* sBlendState[static_cast<int>(EnumUtility::GetCount<BlendState>())]; // ブレンド ステート ピクセルシェーダーからの出力を、すでにレンダーターゲットにある色とどのように混ぜ合わせるか
	static ID3D11BlendState* sBlendStateATC;				 // Alpha To Coverage（MSAA用半透明）らしい


	static ID3D11RasterizerState* sRasterizerSolid;
	static ID3D11RasterizerState* sRasterizerSolidNoCull;	//板ポリゴンを頂点の並び順に関係なく描くための両面描画
	static ID3D11RasterizerState* sRasterizerWireframe;
	static std::unique_ptr<OutlineRenderer> sOutlineRenderer; // 全ウィンドウ・全モデルで共有
	static std::unique_ptr<ShadowRenderer> sShadowRenderer; // 全ウィンドウで共有するShadow資源

	ID3D11Buffer* mLightConstantBuffer = nullptr;						//ライトの定数バッファ


	HRESULT CreateOffscreenResources(uint32_t width, uint32_t height);
	void ReleaseSizeDependentResources(); // ウィンドウサイズに合わせて作るリソースを解放
	static HRESULT InitTextRendering(); // 共通のDirect2D・DirectWrite基盤を初期化

public:
	Renderer();
	~Renderer();

	static HRESULT InitDevice();	// 全体開始時
	HRESULT InitWindow(uint32_t width, uint32_t height, HWND hWnd);
	// ウィンドウ単位
	void UninitWindow();       // ウィンドウ単位
	static void UninitDevice();// 全体終了時

	HRESULT CreateRenderAndDepthResources(uint32_t width, uint32_t height);

	/**
	 * @brief 通常Scene Passで共通して必要な描画状態を明示的に設定する
	 *
	 * Shadow Passなど直前のPassが残したGPU状態に依存しないよう、描画先、Viewport、
	 * 固定機能State、Scene共通のConstantBufferとShadowリソースをここで設定する。
	 * @return なし
	 */
	void BeginScenePass();

	/**
	 * @brief 描き終えた画面をウィンドウへ表示する
	 * @param canWaitForVSync falseなら、垂直同期の設定に関係なく画面の更新を待たずに表示する
	 */
	void DrawEnd(bool canWaitForVSync = true);

	/**
	 * @brief クライアント寸法に合わせてSwapChainと画面サイズ依存の描画先を作り直す
	 * @param width 新しいクライアント領域の幅
	 * @param height 新しいクライアント領域の高さ
	 * @return 再生成に成功した場合はS_OK
	 */
	HRESULT ResizeWindow(int width, int height);


	static void SetATCEnabled(bool enable);


    void SetWorldViewProjection2D();
    void SetWorldMatrix(DirectX::SimpleMath::Matrix* worldMatrix);


    void SetViewMatrix(DirectX::SimpleMath::Matrix* viewMatrix);
    void SetProjectionMatrix(DirectX::SimpleMath::Matrix* projectionMatrix);
	/**
	 * @brief このウィンドウへ最後に設定したビュー行列を返す
	 * @return 転置前のビュー行列。ビルボードをこのウィンドウのカメラへ向けるために使う
	 */
	const DirectX::SimpleMath::Matrix& GetViewMatrix() const { return mViewMatrix; }
	/**
	 * @brief このウィンドウへ最後に設定した投影行列を返す
	 * @return 転置前の投影行列。窓のぼかしをカメラとの距離に合わせるために使う
	 */
	const DirectX::SimpleMath::Matrix& GetProjectionMatrix() const { return mProjectionMatrix; }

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
	/**
	 * @brief 不透明物体の後ろの景色を読む窓ガラスを描く状態へ切り替える
	 *
	 * 深度を書き込み、ガラスの奥にある炎などが後続の半透明パスでガラスより手前に出ないようにする。
	 */
	void BeginGlassPass();
	/** @brief ガラス描画の裏面除去の設定をScene Pass既定へ戻す */
	void EndGlassPass();
	/**
	 * @brief ここまでのシーン描画結果のコピーを、ぼかし用のミップ付きで返す
	 *
	 * ガラスが見えないフレームのコピーを省くため、Scene Passごとに最初の呼び出しでだけコピーする。
	 * 描画先として使用中のテクスチャはシェーダーから読めないので、コピーが必要になる。
	 * @return コピーを読むためのビュー。作成に失敗した場合はnullptr
	 */
	ID3D11ShaderResourceView* GetSceneColorCopy();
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


	static ID3D11Device* GetDevice(void) { return sDevice; }
	/** @brief 描画デバイスが使うGPU名をUTF-8で返す。取得できていない場合は空文字列を返す */
	static const std::string& GetGPUName() { return sGPUName; }
	/**
	 * @brief 描画用コンテキストを返す
	 *
	 * immediate contextはスレッドセーフではなく、ワーカーから使うと描画中のメインスレッドとぶつかる。
	 * ロード画面の裏でシーンを生成する処理が誤って使った場合に気づけるよう、Debugビルドでは作成したスレッド以外からの取得を止める。
	 * @return 描画用コンテキスト
	 */
	static ID3D11DeviceContext* GetDeviceContext(void)
	{
		assert(sDeviceContextThreadId == std::thread::id{} || sDeviceContextThreadId == std::this_thread::get_id());
		return sDeviceContext;
	}
	static ShadowRenderer* GetShadowRenderer(void) { return sShadowRenderer.get(); }

	static HRESULT CompileShader(const char* szFileName, LPCSTR szEntryPoint, LPCSTR szShaderModel, void** ppShaderObject, int* pShaderObjectSize);
	static void SetDepthState(DepthState state);
	// 通常描画直後の頂点・インデックス・WVPを再利用する。変更したGPU状態は復元する。
	void DrawMeshOutline(const std::vector<Subset>& subsets, float width,
		const DirectX::SimpleMath::Color& color);
	static HRESULT CreateVertexShader(ID3D11VertexShader** ppVertexShader, ID3D11InputLayout** ppVertexLayout, D3D11_INPUT_ELEMENT_DESC* pLayout, unsigned int numElements, const char* szFileName);
	static HRESULT CreatePixelShader(ID3D11PixelShader** pixelShader, const char* fileName);

	/**
	 * @brief ジオメトリシェーダーを作成する
	 *
	 * 頂点・ピクセルシェーダーと同じく、最新の.csoがあれば読み込み、無いか古い場合だけgs_5_0でコンパイルする。
	 * @param geometryShader 作成したシェーダーの格納先
	 * @param fileName HLSLファイルのパス
	 * @return 作成結果
	 */
	static HRESULT CreateGeometryShader(ID3D11GeometryShader** geometryShader, const char* fileName);

	static bool CreateVertexBuffer(unsigned int stride, unsigned int vertexnum, void* vertexdata, ID3D11Buffer** pVertexBuffer);
	static bool CreateIndexBuffer(unsigned int stride, unsigned int indexnum, void* indexdata, ID3D11Buffer** pIndexBuffer);
	static bool CreateVertexBufferWrite(unsigned int stride, unsigned int vertexnum, void* vertexdata, ID3D11Buffer** pVertexBuffer);

	/**
	 * @brief CPUから書き込めない定数バッファを作成する
	 *
	 * 初期データを渡すと、描画用コンテキストを使わずに中身を設定できる。
	 * ロード画面の裏のワーカーから呼んでも、描画中のメインスレッドとぶつからない。
	 * @param bytesize バッファの大きさ（バイト）
	 * @param pConstantBuffer 作成したバッファの格納先
	 * @param initialData 作成時に書き込むデータ。nullptrなら中身は未設定
	 * @return 作成できた場合はtrue
	 */
	static bool CreateConstantBuffer(unsigned int bytesize, ID3D11Buffer** pConstantBuffer, const void* initialData = nullptr);

	/**
	 * @brief 画面端で反対側の色を読まないよう、端の色を延ばす線形補間サンプラーを作成する
	 * @param samplerState 作成したサンプラーの出力先
	 * @return 作成結果
	 */
	static HRESULT CreateLinearClampSampler(ID3D11SamplerState** samplerState);

	//=============================================================================
	// ブレンド ステート設定
	//=============================================================================
	static void SetBlendState(BlendState blendState)
	{
		// enum classは配列の添字に直接使えないため、範囲確認とアクセスは整数へ変換して行う。
		const int index = static_cast<int>(blendState);
		if (index >= 0 && index < static_cast<int>(EnumUtility::GetCount<BlendState>())) {
			float blendFactor[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
			sDeviceContext->OMSetBlendState(sBlendState[index], blendFactor, 0xffffffff);
		}
	}

	// 幅を取得
	uint32_t GetWidth() const { return mWidth; }
	// 高さを取得
	uint32_t GetHeight() const { return mHeight; }

	RenderViewFilter& GetViewFilter() { return mViewFilter; }
	const RenderViewFilter& GetViewFilter() const { return mViewFilter; }
};

