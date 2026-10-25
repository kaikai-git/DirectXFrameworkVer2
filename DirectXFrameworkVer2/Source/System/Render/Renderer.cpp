#include "Renderer.h"
#include <locale.h>
#include "PostProcess/PostProcess.h"
#include "System/Render/UI/UIDefine.h"
#include "System/Render/Text/TextRenderer.h"
#include "OutlineRenderer.h"
#include "System/Render/Shadow/ShadowRenderer.h"
#include "ShadowTypes.h"
using namespace DirectX::SimpleMath;

Renderer::Renderer() = default;
Renderer::~Renderer() = default;

//Direct3Dのバージョン
D3D_FEATURE_LEVEL Renderer::m_FeatureLevel = D3D_FEATURE_LEVEL_11_0;
// デバイス＝DirectXの各種機能を作る ※ID3D11で始まるポインタ型の変数は、解放する必要がある
ID3D11Device* Renderer::m_pDevice{};
// コンテキスト＝描画関連を司る機能
ID3D11DeviceContext* Renderer::m_pDeviceContext{};
// デプスステンシルステート

ID3D11BlendState* Renderer::m_pBlendState[MAX_BLENDSTATE]; // ブレンドステート配列
ID3D11BlendState* Renderer::m_pBlendStateATC{}; // 特定のアルファテストとカバレッジ（ATC）用のブレンドステート

//ラスタライザ
ID3D11RasterizerState* Renderer::m_pRasterizerSolid = nullptr;
ID3D11RasterizerState* Renderer::m_pRasterizerSolidNoCull = nullptr;
ID3D11RasterizerState* Renderer::m_pRasterizerWireframe = nullptr;

std::unique_ptr<OutlineRenderer> Renderer::mOutlineRenderer;
std::unique_ptr<ShadowRenderer> Renderer::mShadowRenderer;

ID3D11DepthStencilState* Renderer::m_pDepthStates[static_cast<int>(DepthState::MAX)]{};

//--------------------------------------------------------------------------------------
//全体で一回の初期化処理(Device,DeviceContext,BlendState,DepthStencilState,RasterizerState,Sampler)作成
//--------------------------------------------------------------------------------------
HRESULT Renderer::InitDevice()
{
	HRESULT hr = S_OK;

	////DeviceとContextだけ作る
	hr = D3D11CreateDevice(
		nullptr,
		D3D_DRIVER_TYPE_HARDWARE,
		nullptr,
		D3D11_CREATE_DEVICE_BGRA_SUPPORT, // Direct2Dとの連携に必要
		nullptr,
		0,
		D3D11_SDK_VERSION,
		&m_pDevice,
		&m_FeatureLevel,
		&m_pDeviceContext
	);

	if (FAILED(hr)) return hr;


	// ラスタライザステート設定
	// solid（既存の設定）
	D3D11_RASTERIZER_DESC rasterizerDesc{};
	rasterizerDesc.FillMode = D3D11_FILL_SOLID; //ソリッド
	rasterizerDesc.CullMode = D3D11_CULL_BACK; //ポリゴン裏をカリング
	rasterizerDesc.DepthClipEnable = TRUE;
	rasterizerDesc.MultisampleEnable = FALSE;
	hr = m_pDevice->CreateRasterizerState(&rasterizerDesc, &m_pRasterizerSolid);
	if (FAILED(hr)) return hr;

	// solid（両面描画）
	// ビルボードはカメラの向きから板を組み立てるため、頂点の並び順で表裏が決まらないよう裏面も描く。
	rasterizerDesc.CullMode = D3D11_CULL_NONE;
	hr = m_pDevice->CreateRasterizerState(&rasterizerDesc, &m_pRasterizerSolidNoCull);
	if (FAILED(hr)) return hr;

	// wireframe
	rasterizerDesc.FillMode = D3D11_FILL_WIREFRAME;
	rasterizerDesc.CullMode = D3D11_CULL_NONE; // ワイヤーで見やすくするなら裏面カリング無効
	m_pDevice->CreateRasterizerState(&rasterizerDesc, &m_pRasterizerWireframe);

	if (FAILED(hr)) return hr;
	m_pDeviceContext->RSSetState(m_pRasterizerSolid);	//デフォルトはワイヤーフレーム表示


	// ブレンド ステート生成
	D3D11_BLEND_DESC BlendDesc{};
	BlendDesc.AlphaToCoverageEnable = FALSE;                     // アルファ・トゥ・カバレッジを無効化（透明度をカバレッジとして利用しない）
	BlendDesc.IndependentBlendEnable = TRUE;                     // 各レンダーターゲットに対して個別のブレンド設定を有効化
	BlendDesc.RenderTarget[0].BlendEnable = FALSE;               // ブレンドを無効に設定（不透明な描画）
	BlendDesc.RenderTarget[0].SrcBlend = D3D11_BLEND_SRC_ALPHA;  // ソース（描画するピクセル）のアルファ値を使用
	BlendDesc.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA; // デスティネーション（既存のピクセル）の逆アルファ値を使用
	BlendDesc.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;      // ソースとデスティネーションを加算する操作
	BlendDesc.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;   // ソースのアルファ値をそのまま使用
	BlendDesc.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_ZERO; // デスティネーションのアルファ値を無視
	BlendDesc.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD; // アルファ値に対して加算操作を行う
	BlendDesc.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL; // レンダーターゲットのカラーチャンネル書き込みマスク
	hr = m_pDevice->CreateBlendState(&BlendDesc, &m_pBlendState[0]);
	if (FAILED(hr)) return hr;

	// ブレンド ステート生成 (アルファ ブレンド用)
	//BlendDesc.AlphaToCoverageEnable = TRUE;
	BlendDesc.RenderTarget[0].BlendEnable = TRUE;
	hr = m_pDevice->CreateBlendState(&BlendDesc, &m_pBlendState[1]);
	if (FAILED(hr)) return hr;

	// ブレンド ステート生成 (加算合成用)
	BlendDesc.RenderTarget[0].DestBlend = D3D11_BLEND_ONE;
	hr = m_pDevice->CreateBlendState(&BlendDesc, &m_pBlendState[2]);
	if (FAILED(hr)) return hr;

	// ブレンド ステート生成 (減算合成用)
	BlendDesc.RenderTarget[0].BlendOp = D3D11_BLEND_OP_REV_SUBTRACT;
	hr = m_pDevice->CreateBlendState(&BlendDesc, &m_pBlendState[3]);
	if (FAILED(hr)) return hr;

	// ブレンド ステート生成 (乗算済みアルファ用)
	// Direct2Dは文字のRGBをアルファ値で乗算した状態で出力するため、
	// RGBへアルファを二重に掛けない合成式を使う。
	BlendDesc.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
	BlendDesc.RenderTarget[0].SrcBlend = D3D11_BLEND_ONE;
	BlendDesc.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
	hr = m_pDevice->CreateBlendState(&BlendDesc, &m_pBlendState[BS_PREMULTIPLIED_ALPHA]);
	if (FAILED(hr)) return hr;

	// 次に別のブレンドステートを作る処理が増えても、従来の既定値を維持する。
	BlendDesc.RenderTarget[0].SrcBlend = D3D11_BLEND_SRC_ALPHA;
	BlendDesc.RenderTarget[0].DestBlend = D3D11_BLEND_ONE;

	SetBlendState(BS_ALPHABLEND);

	// デプスステンシルステート設定
	{
		//ReadWriteの場合、深度テストを有効にし、描画したピクセルの深度値も書き込む
		D3D11_DEPTH_STENCIL_DESC depthStencilDesc{};
		depthStencilDesc.DepthEnable = TRUE;							//DepthEnable 深度テストを有効にする設定 深度テスト:描画するピクセルが既に描かれている物体より手前にあるか、奥にあるかを判定
		depthStencilDesc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;	//DepthWriteMask 描画したピクセルの深度値を、深度バッファへ書き込むかを設定 今回は書き込む
		depthStencilDesc.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;		//DepthFunc どのような条件なら深度テストを通過させるかを指定
		depthStencilDesc.StencilEnable = FALSE;							//StencilEnable  ステンシルバッファは画面上の各ピクセルに番号やマスクを記録して、特定の範囲だけ描画するために使う

		hr = m_pDevice->CreateDepthStencilState(&depthStencilDesc, &m_pDepthStates[static_cast<int>(DepthState::ReadWrite)]); 
		if (FAILED(hr)) return hr;

		//ReadOnlyの場合、深度テストを有効にするが、描画したピクセルの深度値は書き込まない
		depthStencilDesc.DepthEnable = TRUE;
		depthStencilDesc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
		hr = m_pDevice->CreateDepthStencilState(&depthStencilDesc, &m_pDepthStates[static_cast<int>(DepthState::ReadOnly)]); 
		if (FAILED(hr)) return hr;

		//Disabledの場合、深度テストを無効にする。
		// デバッグ表示やUI向け。既存の3D形状に隠されず、後続描画の深度判定にも影響を残さない。
		depthStencilDesc.DepthEnable = FALSE;
		depthStencilDesc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
		hr = m_pDevice->CreateDepthStencilState(&depthStencilDesc, &m_pDepthStates[static_cast<int>(DepthState::Disabled)]);
		if (FAILED(hr)) return hr;
	}
	
	// サンプラーステート設定
	D3D11_SAMPLER_DESC smpDesc{};
	smpDesc.Filter = D3D11_FILTER_ANISOTROPIC;
	smpDesc.AddressU = D3D11_TEXTURE_ADDRESS_WRAP;
	smpDesc.AddressV = D3D11_TEXTURE_ADDRESS_WRAP;
	smpDesc.AddressW = D3D11_TEXTURE_ADDRESS_WRAP;
	smpDesc.MaxAnisotropy = 4;
	smpDesc.MaxLOD = D3D11_FLOAT32_MAX;

	ID3D11SamplerState* samplerState{};
	hr = m_pDevice->CreateSamplerState(&smpDesc, &samplerState);
	if (FAILED(hr)) return hr;

	m_pDeviceContext->PSSetSamplers(0, 1, &samplerState);
	samplerState->Release();

	auto outlineRenderer = std::make_unique<OutlineRenderer>();
	hr = outlineRenderer->Initialize();
	if (FAILED(hr)) return hr;
	mOutlineRenderer = std::move(outlineRenderer);


	auto shadowRenderer = std::make_unique<ShadowRenderer>();
	hr = shadowRenderer->Initialize();

	if (FAILED(hr)) return hr;
	mShadowRenderer = std::move(shadowRenderer);

	return InitTextRendering();
}

void Renderer::DrawMeshOutline(const std::vector<SUBSET>& subsets, float width, const Color& color)
{
	if (mOutlineRenderer)
	{
		mOutlineRenderer->Draw(m_pDeviceContext, subsets, width, color);
	}
}

HRESULT Renderer::InitTextRendering()
{
	return TextRenderer::GetInstance().Initialize(m_pDevice);
}

/**
 * @brief ウィンドウごとのSwapChainと描画リソースを初期化する
 * @param _width 初期クライアント領域の幅
 * @param _height 初期クライアント領域の高さ
 * @param hWnd 描画先のウィンドウ
 * @return 初期化結果
 */
HRESULT Renderer::InitWIndow(uint32_t _width, uint32_t _height, HWND hWnd)
{
	HRESULT hr = S_OK;

	width = _width;
	height = _height;

	////スワップチェーン作成
	DXGI_SWAP_CHAIN_DESC swapChainDesc{};
	swapChainDesc.BufferCount = 1; // バックバッファの数を1に設定（ダブルバッファリング）
	swapChainDesc.BufferDesc.Width = _width; // バッファの幅をウィンドウサイズに合わせる
	swapChainDesc.BufferDesc.Height = _height; // バッファの高さをウィンドウサイズに合わせる
	swapChainDesc.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM; // バッファのピクセルフォーマットを設定
	swapChainDesc.BufferDesc.RefreshRate.Numerator = 60; // リフレッシュレートを設定（Hz）
	swapChainDesc.BufferDesc.RefreshRate.Denominator = 1;
	swapChainDesc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT; // バッファの使用用途を設定
	swapChainDesc.OutputWindow = hWnd; // スワップチェーンのターゲットウィンドウを設定
	swapChainDesc.SampleDesc.Count = 1; // マルチサンプリングの設定（アンチエイリアスのサンプル数とクオリティ）
	swapChainDesc.SampleDesc.Quality = 0; //同上
	swapChainDesc.Windowed = TRUE; // ウィンドウモード（フルスクリーンではなく、ウィンドウモードで実行）


	// Factory経由でSwapChainを作る。サンプルのままだと個別にswapchainが作れないため
	IDXGIDevice* dxgiDevice;
	m_pDevice->QueryInterface(__uuidof(IDXGIDevice), (void**)&dxgiDevice);

	IDXGIAdapter* adapter;
	dxgiDevice->GetAdapter(&adapter);

	IDXGIFactory* factory;
	adapter->GetParent(__uuidof(IDXGIFactory), (void**)&factory);

	hr = factory->CreateSwapChain(m_pDevice, &swapChainDesc, &m_pSwapChain);
	if (SUCCEEDED(hr))
	{
		// Alt+EnterでDXGIの排他モードへ移行しないよう、切り替えをWin32側へ一本化する。
		hr = factory->MakeWindowAssociation(hWnd, DXGI_MWA_NO_ALT_ENTER);
	}

	dxgiDevice->Release();
	adapter->Release();
	factory->Release();
	if (FAILED(hr)) return hr;
	


	//// レンダーターゲットビュー・デプスステンシルバッファ・デプスステンシルビュー作成
	hr = CreateRenderAndDepethResources(_width, _height);
	if (FAILED(hr)) return hr;


	// 定数バッファ生成
	D3D11_BUFFER_DESC bufferDesc{};
	bufferDesc.ByteWidth = sizeof(DirectX::SimpleMath::Matrix);
	bufferDesc.Usage = D3D11_USAGE_DEFAULT;
	bufferDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
	bufferDesc.CPUAccessFlags = 0;
	bufferDesc.MiscFlags = 0;
	bufferDesc.StructureByteStride = sizeof(float);

	hr = m_pDevice->CreateBuffer(&bufferDesc, NULL, &m_pWorldBuffer);
	if (FAILED(hr)) return hr;

	hr = m_pDevice->CreateBuffer(&bufferDesc, NULL, &m_pViewBuffer);
	if (FAILED(hr)) return hr;

	hr = m_pDevice->CreateBuffer(&bufferDesc, NULL, &m_pProjectionBuffer);
	if (FAILED(hr)) return hr;

	//ライト用定数バッファ作成
	if (!CreateConstantBuffer(sizeof(LightConstantBuffer),&m_pLightConstantBuffer))
	{
		return E_FAIL;
	}	

	//UI用定数バッファ作成
	if (!CreateConstantBuffer(sizeof(UIScreenConstantBuffer), &m_pUIScreenConstantBuffer))
	{
		return E_FAIL;
	}

	//ポストプロセス作成と初期化
	mPostProcess = std::make_unique<PostProcess>();
	if (!mPostProcess->Initialize())
	{
		return E_FAIL;
	}

	return S_OK;
}


/**
 * @brief バックバッファ、深度バッファ、Scene描画先を同じ寸法で作成する
 * @param width 描画先の幅
 * @param height 描画先の高さ
 * @return 作成結果
 */
HRESULT Renderer::CreateRenderAndDepethResources(uint32_t width, uint32_t height)
{
	//レンダーターゲットビュー作成
	ID3D11Texture2D* renderTarget{};
	HRESULT hr = m_pSwapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), (LPVOID*)&renderTarget);
	if (FAILED(hr)) return hr;

	if (renderTarget != nullptr)hr = m_pDevice->CreateRenderTargetView(renderTarget, NULL, &m_pBackBufferRenderTargetView);
	renderTarget->Release();
	if (FAILED(hr))return hr;

	//デプスステンシルバッファ作成
	//(デプスバッファ = 深度バッファ = Zバッファ) ->奥行きを判定して前後関係を正しく描画する
	ID3D11Texture2D* depthStencile{};
	D3D11_TEXTURE2D_DESC textureDesc{};
	textureDesc.Width = width;							//バッファの幅をスワップチェーンに合わせる
	textureDesc.Height = height; // バッファの高さをスワップチェーンに合わせる
	textureDesc.MipLevels = 1;                            // ミップレベルは1（ミップマップは使用しない）
	textureDesc.ArraySize = 1;                            // テクスチャの配列サイズ（通常1）
	textureDesc.Format = DXGI_FORMAT_D16_UNORM;           // フォーマットは16ビットの深度バッファを使用
	textureDesc.SampleDesc.Count = 1;                     // スワップチェーンと同じサンプル設定
	textureDesc.SampleDesc.Quality = 0;                   // 同上
	textureDesc.Usage = D3D11_USAGE_DEFAULT;              // 使用方法はデフォルト（GPUで使用）
	textureDesc.BindFlags = D3D11_BIND_DEPTH_STENCIL;     // 深度ステンシルバッファとして使用
	textureDesc.CPUAccessFlags = 0;                       // CPUからのアクセスは不要
	textureDesc.MiscFlags = 0;                            // その他のフラグは設定なし

	hr = m_pDevice->CreateTexture2D(&textureDesc, NULL, &depthStencile);
	if (FAILED(hr)) return hr;

	//デプスステンシルビュー作成
	D3D11_DEPTH_STENCIL_VIEW_DESC depthStencilViewDesc{};
	depthStencilViewDesc.Format = textureDesc.Format;		//デプスステンシルバッファのフォーマットを設定
	depthStencilViewDesc.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;	//ビューの次元を2Dテクスチャとして設定（2Dテクスチャ用のデプスステンシルビュー）
	depthStencilViewDesc.Flags = 0; // 特別なフラグは設定しない（デフォルトの動作）

	hr = m_pDevice->CreateDepthStencilView(depthStencile, &depthStencilViewDesc, &m_pDepthStencilView);
	depthStencile->Release();
	if (FAILED(hr)) return hr;

	//オフスクリーン作成
	hr = CreateOffscreenResources(width, height);
	if (FAILED(hr))
	{
		return hr;
	}

	return S_OK;

}


/**
 * @brief ポストプロセス用のオフスクリーン作成
 *
 * @param width
 * @param height
 * @return 
 */
HRESULT Renderer::CreateOffscreenResources(uint32_t width,uint32_t height)
{
	D3D11_TEXTURE2D_DESC textureDesc{};
	textureDesc.Width = width;
	textureDesc.Height = height;
	textureDesc.MipLevels = 1;
	textureDesc.ArraySize = 1;
	textureDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	textureDesc.SampleDesc.Count = 1;
	textureDesc.SampleDesc.Quality = 0;
	textureDesc.Usage = D3D11_USAGE_DEFAULT;
	textureDesc.BindFlags =
		D3D11_BIND_RENDER_TARGET |
		D3D11_BIND_SHADER_RESOURCE;

	HRESULT hr = m_pDevice->CreateTexture2D(&textureDesc,nullptr,&m_pSceneTexture);

	if (FAILED(hr))
	{
		return hr;
	}

	hr = m_pDevice->CreateRenderTargetView(
		m_pSceneTexture,
		nullptr,
		&m_pSceneRenderTargetView);

	if (FAILED(hr))
	{
		return hr;
	}

	hr = m_pDevice->CreateShaderResourceView(
		m_pSceneTexture,
		nullptr,
		&m_pSceneShaderResourceView);

	return hr;
}

/**
 * @brief Win32のクライアント寸法に合わせて画面サイズ依存リソースを再生成する
 * @param newWidth 新しいクライアント領域の幅
 * @param newHeight 新しいクライアント領域の高さ
 * @return 再生成に成功した場合はS_OK
 */
HRESULT Renderer::ResizeWindow(int newWidth, int newHeight)
{
	if (!m_pSwapChain || newWidth <= 0 || newHeight <= 0 ||
		(width == static_cast<uint32_t>(newWidth) && height == static_cast<uint32_t>(newHeight)))
	{
		return S_OK;
	}

	const uint32_t previousWidth = width;
	const uint32_t previousHeight = height;
	const auto releaseSizeResources = [this]()
	{
		SAFE_RELEASE(m_pSceneShaderResourceView);
		SAFE_RELEASE(m_pSceneRenderTargetView);
		SAFE_RELEASE(m_pSceneTexture);
		SAFE_RELEASE(m_pDepthStencilView);
		SAFE_RELEASE(m_pBackBufferRenderTargetView);
	};

	// ResizeBuffersの前にバックバッファへの参照を外す。共有ContextのSamplerなどは維持する。
	m_pDeviceContext->OMSetRenderTargets(0, nullptr, nullptr);
	ID3D11ShaderResourceView* nullResource = nullptr;
	m_pDeviceContext->PSSetShaderResources(0, 1, &nullResource);
	m_pDeviceContext->Flush();	//Contextに溜まっているGPUコマンドをドライバへ送る
	releaseSizeResources();	//古いサイズのリソースを解放

	//SwapChainが持っているBackBufferを新しいサイズに変更
	HRESULT hr = m_pSwapChain->ResizeBuffers(0, static_cast<UINT>(newWidth),
		static_cast<UINT>(newHeight), DXGI_FORMAT_UNKNOWN, 0);

	if (FAILED(hr))
	{
		CreateRenderAndDepethResources(previousWidth, previousHeight);
		return hr;
	}

	hr = CreateRenderAndDepethResources(static_cast<uint32_t>(newWidth),
		static_cast<uint32_t>(newHeight));
	if (FAILED(hr))
	{
		// 再生成が途中で失敗した場合、直前の描画寸法へ戻して描画を継続できるようにする。
		releaseSizeResources();
		if (SUCCEEDED(m_pSwapChain->ResizeBuffers(0, previousWidth, previousHeight,
			DXGI_FORMAT_UNKNOWN, 0)))
		{
			CreateRenderAndDepethResources(previousWidth, previousHeight);
		}
		return hr;
	}

	width = static_cast<uint32_t>(newWidth);
	height = static_cast<uint32_t>(newHeight);
	D3D11_VIEWPORT viewport{};
	viewport.Width = static_cast<FLOAT>(width);
	viewport.Height = static_cast<FLOAT>(height);
	viewport.MinDepth = 0.0f;
	viewport.MaxDepth = 1.0f;
	m_pDeviceContext->RSSetViewports(1, &viewport);
	return S_OK;
}


//--------------------------------------------------------------------------------------
//ウィンドウの終了処理
//--------------------------------------------------------------------------------------
void Renderer::UninitWindow()
{
	//定数バッファの解放
	SAFE_RELEASE(m_pWorldBuffer);
	SAFE_RELEASE(m_pViewBuffer);
	SAFE_RELEASE(m_pProjectionBuffer);
	SAFE_RELEASE(m_pLightConstantBuffer);
	SAFE_RELEASE(m_pUIScreenConstantBuffer);

	mPostProcess.reset();

	SAFE_RELEASE(m_pSceneShaderResourceView);
	SAFE_RELEASE(m_pSceneRenderTargetView);
	SAFE_RELEASE(m_pSceneTexture);

	SAFE_RELEASE(m_pDepthStencilView);
	SAFE_RELEASE(m_pBackBufferRenderTargetView);
	SAFE_RELEASE(m_pSwapChain);


}

//--------------------------------------------------------------------------------------
//全体の終了処理static
//--------------------------------------------------------------------------------------
void Renderer::UninitDevice()
{
	// D3D11デバイスより先に文字描画基盤を解放する。
	TextRenderer::GetInstance().Shutdown();

	if (m_pDeviceContext)
	{
		m_pDeviceContext->ClearState();

	}
	mShadowRenderer.reset();
	mOutlineRenderer.reset();

	for (int i = 0; i < static_cast<int>(DepthState::MAX); i++)
	{
		SAFE_RELEASE(m_pDepthStates[i]);
	}
	for (int i = 0; i < MAX_BLENDSTATE; i++)
	{
		SAFE_RELEASE(m_pBlendState[i]);
	}
	SAFE_RELEASE(m_pDeviceContext);
	SAFE_RELEASE(m_pDevice);


	//ラスタライザを解放
	SAFE_RELEASE(m_pRasterizerSolid);
	SAFE_RELEASE(m_pRasterizerSolidNoCull);
	SAFE_RELEASE(m_pRasterizerWireframe);
}




/**
 * @brief 通常Scene Passで共通して必要な描画状態を明示的に設定する
 *
 * Shadow PassからScene Passへ切り替わる際に、前のPassのViewportやShader Stageへ依存
 * すると、複数WindowやShadow無効時だけ描画結果が変わる可能性がある。そのため、Mesh
 * ごとに変わるShaderやInputLayoutは各Rendererへ任せ、Scene全体で共有する状態だけを
 * この関数で毎回設定する。
 */
void Renderer::BeginScenePass()
{
	if (!m_pDeviceContext)
	{
		return;
	}

	//画面塗りつぶし色
	const float clearColor[4] = { 0.1f, 0.1f, 0.1f, 1.0f };

	// ビューポート設定
	// Shadow Passで設定された解像度のViewportを、Window描画用の大きさへ戻す。
	D3D11_VIEWPORT viewport{};
	viewport.Width = static_cast<FLOAT>(width);   // ビューポートの幅
	viewport.Height = static_cast<FLOAT>(height); // ビューポートの高さ
	viewport.MinDepth = 0.0f;                     // 深度範囲の最小値
	viewport.MaxDepth = 1.0f;                     // 深度範囲の最大値
	viewport.TopLeftX = 0.0f;                     // ビューポートの左上隅のX座標
	viewport.TopLeftY = 0.0f;                     // ビューポートの左上隅のY座標
	m_pDeviceContext->RSSetViewports(1, &viewport);

	//描画先のキャンパスと使用する深度バッファを指定する
	// Scene Passの描画先を明示し、ShadowMapのDSVが残った状態で描画しないようにする。
	m_pDeviceContext->OMSetRenderTargets(
		1,
		&m_pSceneRenderTargetView,
		m_pDepthStencilView);
	//ポストプロセスなどで描画先を切り替える場合も、Scene Pass開始時に元へ戻す。

	// Scene Passで共通する固定機能Stateを設定する。Mesh専用Stateは各Rendererが設定する。
	m_pDeviceContext->RSSetState(m_pRasterizerSolid);
	// 3D描画の前後関係を深度バッファで判定する
	SetDepthState(DepthState::ReadWrite);
	SetBlendState(BS_NONE);

	//ウィンドウごとに定数バッファを指定
	// 通常の3D頂点Shaderが共有する行列BufferをScene Pass開始時に再バインドする。
	m_pDeviceContext->VSSetConstantBuffers(0, 1, &m_pWorldBuffer);
	m_pDeviceContext->VSSetConstantBuffers(1, 1, &m_pViewBuffer);
	m_pDeviceContext->VSSetConstantBuffers(2, 1, &m_pProjectionBuffer);
	// 通常のPixel Shaderが参照するLight BufferもScene共通Stateとして再バインドする。
	m_pDeviceContext->PSSetConstantBuffers(3, 1, &m_pLightConstantBuffer);

	// ShadowRendererが保持するScene用リソースを、Shadow Passの実行結果に依存せず設定する。
	if (mShadowRenderer)
	{
		mShadowRenderer->BindSceneResources();
	}
	//else
	//{
	//	// Rendererだけが存在する初期化途中でも、前の描画で残ったShadow参照を使わない。
	//	ID3D11ShaderResourceView* nullResource = nullptr;
	//	ID3D11SamplerState* nullSampler = nullptr;
	//	ID3D11Buffer* nullBuffer = nullptr;
	//	m_pDeviceContext->PSSetShaderResources(
	//		ShadowBinding::ShadowMapTextureSlot,
	//		1,
	//		&nullResource);
	//	m_pDeviceContext->PSSetSamplers(
	//		ShadowBinding::ShadowSamplerSlot,
	//		1,
	//		&nullSampler);
	//	m_pDeviceContext->PSSetConstantBuffers(
	//		ShadowBinding::SceneLightConstantBufferSlot,
	//		1,
	//		&nullBuffer);
	//}

	//描画先キャンパスを塗りつぶし
	// Passの開始時点で前フレームの色を残さない。
	m_pDeviceContext->ClearRenderTargetView(m_pSceneRenderTargetView, clearColor);
	//深度バッファをリセットする
	m_pDeviceContext->ClearDepthStencilView(
		m_pDepthStencilView,
		D3D11_CLEAR_DEPTH,
		1.0f,
		0);
}

//--------------------------------------------------------------------------------------
//描画終了
//--------------------------------------------------------------------------------------
void Renderer::DrawEnd()
{
	// ダブルバッファの切り替えを行い画面を更新する
	m_pSwapChain->Present(1, 0);
}

//=============================================================================
// 深度書き込みの切り替え

//=============================================================================
void Renderer::SetDepthState(DepthState state)
{
	if (!m_pDeviceContext)
	{
		return;
	}

	const int index = static_cast<int>(state);

	m_pDeviceContext->OMSetDepthStencilState(m_pDepthStates[index],0);
}

//--------------------------------------------------------------------------------------
// 頂点シェーダーオブジェクトを生成する
//--------------------------------------------------------------------------------------
HRESULT Renderer::CreateVertexShader(ID3D11VertexShader** ppVertexShader, ID3D11InputLayout** ppVertexLayout, D3D11_INPUT_ELEMENT_DESC* pLayout, unsigned int numElements, const char* szFileName)
{
	void* ShaderObject = nullptr;		//バイト列なのでvoid
	int ShaderObjectSize = 0;

	//ファイルの拡張子に合わせてコンパイル
	HRESULT hr = CompileShader(szFileName,"main","vs_5_0",&ShaderObject,&ShaderObjectSize);
	std::unique_ptr<unsigned char[]> bytecode(static_cast<unsigned char*>(ShaderObject));
	if (FAILED(hr)) return hr;

	//デバイスを使って頂点シェーダーを作成
	hr = m_pDevice->CreateVertexShader(ShaderObject, ShaderObjectSize, NULL, ppVertexShader);
	if (FAILED(hr)) return hr;

	//デバイスを使って頂点レイアウトを作成
	hr = m_pDevice->CreateInputLayout(pLayout, numElements, ShaderObject, ShaderObjectSize, ppVertexLayout);
	if (FAILED(hr))
	{
		(*ppVertexShader)->Release();
		*ppVertexShader = nullptr;
	}
	return hr;
}

HRESULT Renderer::CreatePixelShader(ID3D11PixelShader** ppPixelShader, const char* szFileName)
{
	void* shaderObject = nullptr;
	int shaderObjectSize = 0;

	//ファイルの拡張子に合わせてコンパイル
	HRESULT hr = CompileShader(szFileName, "main", "ps_5_0", &shaderObject, &shaderObjectSize);
	std::unique_ptr<unsigned char[]> bytecode(static_cast<unsigned char*>(shaderObject));
	if (FAILED(hr)) return hr;

	//ピクセルシェーダーを作成
	hr = m_pDevice->CreatePixelShader(shaderObject, shaderObjectSize, nullptr, ppPixelShader);
	if (FAILED(hr)) return hr;


	return S_OK;
}

//--------------------------------------------------------------------------------------
// シェーダーをファイル拡張子に合わせてコンパイル
//--------------------------------------------------------------------------------------
HRESULT Renderer::CompileShader(const char* szFileName, LPCSTR szEntryPoint, LPCSTR szShaderModel, void** ppShaderObject, int* pShaderObjectSize)
{
	//拡張子csoファイル名を作成
	char csoFileName[256];
	const char* dot = strrchr(szFileName, '.');	//最後の'.'を探す(strrchrは文字列の後ろから文字を探す）

	if (dot)
	{
		int baseNameLen = int(dot - szFileName);	//ファイル名の拡張子より前の文字数を計算
		strncpy(csoFileName, szFileName, baseNameLen);	//拡張子がある場合は拡張子をのぞいたファイル名をコピー
		csoFileName[baseNameLen] = '\0';			//終端文字を追加
	}
	else
	{
		strcpy(csoFileName, szFileName);		//拡張子がない場合はそのままコピー
	}
	strcat(csoFileName, ".cso");// ".cso" 拡張子を付加（strcatは文字列を結合）

	//csoファイルがあれば開く
	FILE* fp;
	int ret = fopen_s(&fp, csoFileName, "rb");//rbでバイナリファイルとして読み込み専用で開く
	if (ret == 0)	//成功時
	{
		//ファイルサイズを取得
		fseek(fp, 0, SEEK_END);
		int size = ftell(fp);	
		fseek(fp, 0, SEEK_SET);

		//バイナリデータを読み込み用にメモリ確保
		unsigned char* byteArray = new unsigned char[size];
		fread(byteArray, size, 1, fp);	//byteArray にfpファイルから size バイト分を全部読み込む
		fclose(fp);

		//呼び出し元にポインタとサイズを渡す
		*ppShaderObject = byteArray;
		*pShaderObjectSize = size;
	}
	//csoファイルがなければhlslファイルをコンパイルする
	else
	{
		HRESULT hr = S_OK;
		WCHAR fileName[512];
		size_t wLen = 0;
		int err = 0;

		//文字コードをShirt-JIS->UTF-16に変換
		setlocale(LC_ALL, "japanese");	// ロケールを設定（Windows特有）
		err = mbstowcs_s(&wLen, fileName, 512, szFileName, _TRUNCATE);	//char文字列をWCHAR文字列に変換

		//シェーダーコンパイルオプションを設定
		DWORD dwShaderFlags = D3DCOMPILE_ENABLE_STRICTNESS;	//厳しめにチェックするらしい

		#if defined(DEBUG) || defined(_DEBUG)
				dwShaderFlags |= D3DCOMPILE_DEBUG;	//デバッグビルドの場合はデバッグ情報も含める
		#endif
		
		//コンパイル結果及びエラー情報格納用のBlob
				ID3DBlob* pErrorBlob = nullptr;
				ID3DBlob* pBlob = nullptr;

		//HLSLファイルをコンパイル
		hr = D3DCompileFromFile
		(
			fileName,							//ファイル名
			nullptr,							//マクロ定義なし
			D3D_COMPILE_STANDARD_FILE_INCLUDE,	// #include 対応 
			szEntryPoint,						//エントリーポイント名
			szShaderModel,						//シェーダーモデル
			dwShaderFlags,						//コンパイルフラグ
			0,									//エフェクトフラグ
			&pBlob,								//成功時のコンパイル結果
			&pErrorBlob							//コンパイルエラー出力
		);

		//コンパイル失敗時のエラーメッセージを表示
		if (FAILED(hr))
		{
			if (pErrorBlob != nullptr)
			{
				MessageBoxA(NULL, (char*)pErrorBlob->GetBufferPointer(), "Error", MB_OK);
			}
			SAFE_RELEASE(pErrorBlob);
			SAFE_RELEASE(pBlob);
			return E_FAIL;
		}

		//エラーブロブがあれば解放
		if (pErrorBlob)pErrorBlob->Release();

		//コンパイル成功時のバイナリデータをコピーして呼び出し元に渡す
		*pShaderObjectSize = (int)(pBlob)->GetBufferSize();
		unsigned char* byteArray = new unsigned char[*pShaderObjectSize];
		memcpy(byteArray, pBlob->GetBufferPointer(), *pShaderObjectSize);	//byteArrayにpBlobの内容をコピー
		*ppShaderObject = byteArray;
		SAFE_RELEASE(pBlob);
	}
	return S_OK;
}

//--------------------------------------------------------------------------------------
//インデックスバッファを作成
//--------------------------------------------------------------------------------------
bool Renderer::CreateIndexBuffer(
	unsigned int stride,						//インデックスデータ一つの大きさ
	unsigned int indexnum,						// インデックス数
	void* indexdata,							// インデックスデータ格納メモリ先頭アドレス
	ID3D11Buffer** pIndexBuffer) {				// インデックスバッファ

	//インデックスバッファ生成
	D3D11_BUFFER_DESC bd;
	D3D11_SUBRESOURCE_DATA initData;

	ZeroMemory(&bd, sizeof(bd));					//0で初期化
	bd.Usage = D3D11_USAGE_DEFAULT;					//バッファの使用方
	bd.ByteWidth = stride * indexnum;				//バッファの大きさ
	bd.BindFlags = D3D11_BIND_INDEX_BUFFER;			//インデックスバッファ
	bd.CPUAccessFlags = 0;							//CPUアクセス不要

	ZeroMemory(&initData, sizeof(initData));
	initData.pSysMem = indexdata;					//GPUにコピーしたい元データの場所を指定

	HRESULT hr = m_pDevice->CreateBuffer(&bd, &initData, pIndexBuffer);

	if (FAILED(hr))
	{
		MessageBox(nullptr, "CreateBuffer(index buffer) error", "Error", MB_OK);
		return false;
	}

	return true;
}
									//1頂点当たりのバイト数			//頂点数		//頂点データ格納メモリ先頭アドレス	//頂点バッファ
bool Renderer::CreateVertexBufferWrite(unsigned int stride, unsigned int vertexnum, void* vertexdata, ID3D11Buffer** pVertexBuffer)
{
	HRESULT hr;

	//頂点バッファ生成D3D11_BUFFER_DESCはどのようなバッファを作るかの設定
	D3D11_BUFFER_DESC bd;
	ZeroMemory(&bd, sizeof(bd));
	bd.Usage = D3D11_USAGE_DYNAMIC;					//バッファ使用方法	CPUが頻繁に書き換える
	bd.ByteWidth = stride * vertexnum;				//バッファの大きさ
	bd.BindFlags = D3D11_BIND_VERTEX_BUFFER;		//頂点バッファ
	bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;		//CPUアクセス可能

	//D3D11_SUBRESOURCE_DATAはバッファ作成時に渡す初期データ
	D3D11_SUBRESOURCE_DATA initData;
	ZeroMemory(&initData, sizeof(initData));
	initData.pSysMem = vertexdata;									//バッファの初期値

	hr = m_pDevice->CreateBuffer(&bd, &initData, pVertexBuffer);	//バッファ生成

	if (FAILED(hr))
	{
		MessageBox(nullptr, "CreateBuffer(vertex buffer)error", "Error", MB_OK);
		return false;
	}
	return true;
}

//CPU書き込み不可能なコンスタントバッファを作成
bool Renderer::CreateConstantBuffer(unsigned int bytesize, ID3D11Buffer** pConstantBuffer)
{
	//コンスタントバッファ生成
	D3D11_BUFFER_DESC bd;

	ZeroMemory(&bd, sizeof(bd));
	bd.Usage = D3D11_USAGE_DEFAULT;				//バッファ使用方法
	bd.ByteWidth = bytesize;					//バッファの大きさ
	bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;	//コンスタントバッファ
	bd.CPUAccessFlags = 0;						//CPUアクセス不要

	HRESULT hr = m_pDevice->CreateBuffer(&bd, nullptr, pConstantBuffer);

	if (FAILED(hr))
	{
		MessageBox(nullptr, "CreateBuffer(constant buffer) error", "Error", MB_OK);
		return false;
	}
	return true;
}

//--------------------------------------------------------------------------------------
// ワールド行列を設定
//--------------------------------------------------------------------------------------
void Renderer::SetWorldMatrix(DirectX::SimpleMath::Matrix* WorldMatrix)
{
	Matrix world;
	world = WorldMatrix->Transpose();	//転置

	//ワールドぎょるえつをGPUに送る
	m_pDeviceContext->UpdateSubresource(m_pWorldBuffer, 0, NULL, &world, 0, 0);
}

//--------------------------------------------------------------------------------------
// ビュー行列を設定
//--------------------------------------------------------------------------------------
void Renderer::SetViewMatrix(Matrix* ViewMatrix)
{
	// ビルボードをこのウィンドウのカメラへ向けられるよう、GPUへ送る前の行列を保持する。
	m_ViewMatrix = *ViewMatrix;

	Matrix view;
	view = ViewMatrix->Transpose(); // 転置

	// ビュー行列をGPU側へ送る
	m_pDeviceContext->UpdateSubresource(m_pViewBuffer, 0, NULL, &view, 0, 0);
}

//--------------------------------------------------------------------------------------
// プロジェクション行列を設定
//--------------------------------------------------------------------------------------
void Renderer::SetProjectionMatrix(Matrix* ProjectionMatrix)
{
	Matrix projection;
	projection = ProjectionMatrix->Transpose(); // 転置

	// プロジェクション行列をGPU側へ送る
	m_pDeviceContext->UpdateSubresource(m_pProjectionBuffer, 0, NULL, &projection, 0, 0);
}


void Renderer::SetLightData(const LightConstantBuffer& lightBuffer)
{
	m_pDeviceContext->UpdateSubresource(
		m_pLightConstantBuffer,
		0,
		nullptr,
		&lightBuffer,
		0,
		0
	);

	m_pDeviceContext->PSSetConstantBuffers(
		3,
		1,
		&m_pLightConstantBuffer
	);
}


void Renderer::ApplyPostProcess(bool applyEffects)
{
	// バックバッファへ切り替える
	m_pDeviceContext->OMSetRenderTargets(
		1,
		&m_pBackBufferRenderTargetView,
		nullptr);

	SetDepthState(DepthState::Disabled);
	SetBlendState(BS_NONE);

	// PostProcessのShader、頂点バッファを設定して描画
	mPostProcess->Draw(m_pSceneShaderResourceView, applyEffects);
}

void Renderer::DrawPostProcessDebugWindow()
{
	if (mPostProcess)
	{
		mPostProcess->DebugWindow();
	}
}

void Renderer::BeginTransparentPass()
{
	// 不透明物体には遮られつつ、炎の黒い余白で後続の炎を遮蔽しないよう深度は読むだけにする。
	SetDepthState(DepthState::ReadOnly);
	// カメラへ向けた板の表裏に依存せず描画する。合成方式は各Componentが選ぶ。
	m_pDeviceContext->RSSetState(m_pRasterizerSolidNoCull);
}

void Renderer::EndTransparentPass()
{
	// Scene Passの既定値へ戻し、後続パスが炎の描画状態を引き継がないようにする。
	SetDepthState(DepthState::ReadWrite);
	SetBlendState(BS_NONE);
	m_pDeviceContext->RSSetState(m_pRasterizerSolid);
}

void Renderer::BeginWorldUIPass()
{
	// ポストプロセス後の画面へ、UIとして常に手前に重ねる。
	m_pDeviceContext->OMSetRenderTargets(
		1,
		&m_pBackBufferRenderTargetView,
		nullptr);

	// 見えているかどうかは描画前にRaycastで判定済みのため、深度による前後判定は行わない。
	// 深度で判定すると、近くから見下ろしたときにアイテム自身のモデルの縁にマーカーの一部が隠れる。
	SetDepthState(DepthState::Disabled);
	SetBlendState(BS_ALPHABLEND);
	m_pDeviceContext->RSSetState(m_pRasterizerSolidNoCull);

	// ポストプロセスが頂点Shaderの定数バッファを差し替えても、カメラの行列で描画できるよう再設定する。
	m_pDeviceContext->VSSetConstantBuffers(0, 1, &m_pWorldBuffer);
	m_pDeviceContext->VSSetConstantBuffers(1, 1, &m_pViewBuffer);
	m_pDeviceContext->VSSetConstantBuffers(2, 1, &m_pProjectionBuffer);
}

void Renderer::EndWorldUIPass()
{
	// 両面描画のまま後続のデバッグ描画やUIへ進むと、半透明のコーンなどで裏面まで重ね塗りされる。
	m_pDeviceContext->RSSetState(m_pRasterizerSolid);
}

/**
 * @brief デバッグ描画用に描画先を戻す
 *
 */
void Renderer::BeginDrawDebugPass()
{
	m_pDeviceContext->OMSetRenderTargets(
		1,
		&m_pBackBufferRenderTargetView,
		m_pDepthStencilView);

	SetDepthState(DepthState::ReadOnly);
	SetBlendState(BS_ALPHABLEND);
}

/**
 * @brief デバッグ描画用に描画先を戻す
 *
 */
void Renderer::BeginUIPass()
{
	m_pDeviceContext->OMSetRenderTargets(
		1,
		&m_pBackBufferRenderTargetView,
		nullptr);

	SetDepthState(DepthState::Disabled);
	SetBlendState(BS_ALPHABLEND);


	//現在のウィンドウサイズをGPUへ送る
	UIScreenConstantBuffer screenBuffer{};
	screenBuffer.screenWidth = static_cast<float>(width);
	screenBuffer.screenHeight = static_cast<float>(height);

	//定数バッファの中身を更新
	m_pDeviceContext->UpdateSubresource(
		m_pUIScreenConstantBuffer,
		0,
		nullptr,
		&screenBuffer,
		0,
		0);

	//UI用定数バッファをVSにセット
	m_pDeviceContext->VSSetConstantBuffers(0,1,&m_pUIScreenConstantBuffer);
}
