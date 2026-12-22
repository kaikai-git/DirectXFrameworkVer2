#include "Renderer.h"
#include <locale.h>
#include "PostProcess/PostProcess.h"
#include "System/Render/UI/UIDefine.h"
#include "System/Render/Text/TextRenderer.h"
#include "OutlineRenderer.h"
#include "System/Render/Shadow/ShadowRenderer.h"
#include "ShadowTypes.h"
#include "Shader.h"
#include "System/GameLoop/FrameRateSettings.h"
#include <dxgi1_6.h>
#include <filesystem>
#include <iostream>
#include <wrl/client.h>
#pragma comment(lib, "dxgi.lib")	// GPUを選ぶためのDXGIファクトリー作成に必要
using namespace DirectX::SimpleMath;

namespace
{
	/**
	 * @brief ビルド時に出力した.csoが、元のHLSLとインクルードファイルの変更をすべて反映しているかを調べる
	 *
	 * HLSLを編集した直後は、ビルドするまで.csoが古いままになる。
	 * その場合も編集内容をすぐ確かめられるよう、古い.csoは使わずに実行時にコンパイルさせる。
	 * @param hlslPath 元のHLSLファイル
	 * @param csoPath ビルド時に出力されたファイル
	 * @return .csoをそのまま読み込んでよい場合はtrue
	 */
	bool IsCompiledShaderUpToDate(const std::filesystem::path& hlslPath, const std::filesystem::path& csoPath)
	{
		std::error_code errorCode;
		const std::filesystem::file_time_type csoTime = std::filesystem::last_write_time(csoPath, errorCode);
		if (errorCode)
		{
			return false;
		}
		const std::filesystem::file_time_type hlslTime = std::filesystem::last_write_time(hlslPath, errorCode);
		// HLSLを同梱しない配布物では比べる相手が無いので、.csoをそのまま使う。
		if (errorCode)
		{
			return true;
		}
		if (hlslTime > csoTime)
		{
			return false;
		}

		// インクルードファイルだけを編集した場合も.csoは古くなる。どのファイルを読み込むかは解析せず、
		// シェーダーフォルダ内の.hlsliをすべて比べる。ファイル数が少なく、.csoの読み込みより十分軽い。
		// 相対パスなら先頭のフォルダ（Shader）全体を、それ以外ならHLSLと同じフォルダだけを調べ、作業フォルダ全体を走査しないようにする。
		if (!hlslPath.has_parent_path())
		{
			return true;
		}
		std::filesystem::path searchRoot = hlslPath.is_relative() ? *hlslPath.begin() : hlslPath.parent_path();
		if (searchRoot == "." || searchRoot == "..")
		{
			searchRoot = hlslPath.parent_path();
		}
		try
		{
			for (const std::filesystem::directory_entry& entry : std::filesystem::recursive_directory_iterator(searchRoot))
			{
				if (entry.path().extension() == ".hlsli" && entry.last_write_time() > csoTime)
				{
					return false;
				}
			}
		}
		catch (const std::filesystem::filesystem_error&)
		{
			// 調べられない場合は古い.csoを使う危険を避け、実行時にコンパイルする。
			return false;
		}
		return true;
	}

	/**
	 * @brief 内蔵GPUと外部GPUを積んだPCで、描画性能の高いGPUのアダプターを選ぶ
	 *
	 * D3D11CreateDeviceへアダプターを指定しないと既定のアダプターが使われ、
	 * ノートPCでは描画性能の低い内蔵GPUで動いてしまうことがある。
	 * @return 高性能GPUのアダプター。選べない環境ではnullptr
	 */
	Microsoft::WRL::ComPtr<IDXGIAdapter1> FindHighPerformanceAdapter()
	{
		Microsoft::WRL::ComPtr<IDXGIFactory1> factory;
		if (FAILED(CreateDXGIFactory1(IID_PPV_ARGS(factory.GetAddressOf()))))
		{
			return nullptr;
		}
		// GPUの性能順での列挙はIDXGIFactory6（Windows 10 1803以降）にしか無いため、
		// 使えない環境では従来どおり既定のアダプターに任せる。
		Microsoft::WRL::ComPtr<IDXGIFactory6> factory6;
		if (FAILED(factory.As(&factory6)))
		{
			return nullptr;
		}
		Microsoft::WRL::ComPtr<IDXGIAdapter1> adapter;
		for (UINT index = 0;
			SUCCEEDED(factory6->EnumAdapterByGpuPreference(
				index, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE, IID_PPV_ARGS(adapter.ReleaseAndGetAddressOf())));
			++index)
		{
			DXGI_ADAPTER_DESC1 desc{};
			if (FAILED(adapter->GetDesc1(&desc)))
			{
				continue;
			}
			// Microsoft Basic Render DriverなどのソフトウェアはGPUより遅いため、高性能側に並んでいても選ばない。
			if (desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE)
			{
				continue;
			}
			return adapter;
		}
		return nullptr;
	}

	/**
	 * @brief 起動ログとパフォーマンスウィンドウに表示するGPU名を取得する
	 * @param device 作成済みのデバイス
	 * @return UTF-8のGPU名。取得または変換に失敗した場合は空文字列
	 * @details
	 * - 既定のGPUで起動した場合も正しい名前を表示できるよう、作成済みのデバイスからアダプターを取得する
	 * - アダプター名をDXGIのUTF-16から表示用のUTF-8へ変換する
	 */
	std::string ReadGPUName(ID3D11Device* device)
	{
		Microsoft::WRL::ComPtr<IDXGIDevice> dxgiDevice;
		Microsoft::WRL::ComPtr<IDXGIAdapter> adapter;
		DXGI_ADAPTER_DESC desc{};
		if (FAILED(device->QueryInterface(IID_PPV_ARGS(dxgiDevice.GetAddressOf()))) ||
			FAILED(dxgiDevice->GetAdapter(adapter.GetAddressOf())) ||
			FAILED(adapter->GetDesc(&desc)))
		{
			return {};
		}
		// UTF-16の各コード単位に最大3バイトを確保すれば、変換後の名前と終端文字が収まる。
		char name[3 * _countof(desc.Description)]{};
		if (WideCharToMultiByte(CP_UTF8, 0, desc.Description, -1, name, static_cast<int>(sizeof(name)), nullptr, nullptr) == 0)
		{
			return {};
		}
		return name;
	}
}

Renderer::Renderer() = default;
Renderer::~Renderer() = default;

//Direct3Dのバージョン
D3D_FEATURE_LEVEL Renderer::sFeatureLevel = D3D_FEATURE_LEVEL_11_0;
// デバイス＝DirectXの各種機能を作る ※ID3D11で始まるポインタ型の変数は、解放する必要がある
ID3D11Device* Renderer::sDevice{};
std::string Renderer::sGPUName;
// コンテキスト＝描画関連を司る機能
ID3D11DeviceContext* Renderer::sDeviceContext{};
std::thread::id Renderer::sDeviceContextThreadId{};
// デプスステンシルステート

ID3D11BlendState* Renderer::sBlendState[static_cast<int>(EnumUtility::GetCount<BlendState>())]; // ブレンドステート配列
ID3D11BlendState* Renderer::sBlendStateATC{}; // 特定のアルファテストとカバレッジ（ATC）用のブレンドステート

//ラスタライザ
ID3D11RasterizerState* Renderer::sRasterizerSolid = nullptr;
ID3D11RasterizerState* Renderer::sRasterizerSolidNoCull = nullptr;
ID3D11RasterizerState* Renderer::sRasterizerWireframe = nullptr;

std::unique_ptr<OutlineRenderer> Renderer::sOutlineRenderer;
std::unique_ptr<ShadowRenderer> Renderer::sShadowRenderer;

ID3D11DepthStencilState* Renderer::sDepthStates[static_cast<int>(EnumUtility::GetCount<DepthState>())]{};

//--------------------------------------------------------------------------------------
//全体で一回の初期化処理(Device,DeviceContext,BlendState,DepthStencilState,RasterizerState,Sampler)作成
//--------------------------------------------------------------------------------------
HRESULT Renderer::InitDevice()
{
	HRESULT hr = S_OK;

	////DeviceとContextだけ作る
	// 内蔵GPUと外部GPUを積んだノートPCでも描画性能の高いGPUで動かすため、アダプターを明示的に選ぶ。
	const Microsoft::WRL::ComPtr<IDXGIAdapter1> adapter = FindHighPerformanceAdapter();
	if (adapter)
	{
		// アダプターを指定する場合、ドライバー種別はUNKNOWNにしないとD3D11CreateDeviceが失敗する。
		hr = D3D11CreateDevice(
			adapter.Get(),
			D3D_DRIVER_TYPE_UNKNOWN,
			nullptr,
			D3D11_CREATE_DEVICE_BGRA_SUPPORT, // Direct2Dとの連携に必要
			nullptr,
			0,
			D3D11_SDK_VERSION,
			&sDevice,
			&sFeatureLevel,
			&sDeviceContext
		);
	}
	// 選んだGPUでデバイスを作れない場合も起動できるよう、従来どおり既定のアダプターで作り直す。
	if (!adapter || FAILED(hr))
	{
		hr = D3D11CreateDevice(
			nullptr,
			D3D_DRIVER_TYPE_HARDWARE,
			nullptr,
			D3D11_CREATE_DEVICE_BGRA_SUPPORT, // Direct2Dとの連携に必要
			nullptr,
			0,
			D3D11_SDK_VERSION,
			&sDevice,
			&sFeatureLevel,
			&sDeviceContext
		);
	}

	if (FAILED(hr)) return hr;
	sDeviceContextThreadId = std::this_thread::get_id();
	sGPUName = ReadGPUName(sDevice);
	if (!sGPUName.empty())
	{
		std::cout << "Renderer: GPU = " << sGPUName << std::endl;
	}


	// ラスタライザステート設定
	// solid（既存の設定）
	D3D11_RASTERIZER_DESC rasterizerDesc{};
	rasterizerDesc.FillMode = D3D11_FILL_SOLID; //ソリッド
	rasterizerDesc.CullMode = D3D11_CULL_BACK; //ポリゴン裏をカリング
	rasterizerDesc.DepthClipEnable = TRUE;
	rasterizerDesc.MultisampleEnable = FALSE;
	hr = sDevice->CreateRasterizerState(&rasterizerDesc, &sRasterizerSolid);
	if (FAILED(hr)) return hr;

	// solid（両面描画）
	// ビルボードはカメラの向きから板ポリゴンを組み立てるため、頂点の並び順で表裏が決まらないよう裏面も描く。
	rasterizerDesc.CullMode = D3D11_CULL_NONE;
	hr = sDevice->CreateRasterizerState(&rasterizerDesc, &sRasterizerSolidNoCull);
	if (FAILED(hr)) return hr;

	// wireframe
	rasterizerDesc.FillMode = D3D11_FILL_WIREFRAME;
	rasterizerDesc.CullMode = D3D11_CULL_NONE; // ワイヤーで見やすくするなら裏面カリング無効
	sDevice->CreateRasterizerState(&rasterizerDesc, &sRasterizerWireframe);

	if (FAILED(hr)) return hr;
	sDeviceContext->RSSetState(sRasterizerSolid);	//デフォルトはワイヤーフレーム表示


	// ブレンド ステート生成
	D3D11_BLEND_DESC blendDesc{};
	blendDesc.AlphaToCoverageEnable = FALSE;                     // アルファ・トゥ・カバレッジを無効化（透明度をカバレッジとして利用しない）
	blendDesc.IndependentBlendEnable = TRUE;                     // 各レンダーターゲットに対して個別のブレンド設定を有効化
	blendDesc.RenderTarget[0].BlendEnable = FALSE;               // ブレンドを無効に設定（不透明な描画）
	blendDesc.RenderTarget[0].SrcBlend = D3D11_BLEND_SRC_ALPHA;  // ソース（描画するピクセル）のアルファ値を使用
	blendDesc.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA; // デスティネーション（既存のピクセル）の逆アルファ値を使用
	blendDesc.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;      // ソースとデスティネーションを加算する操作
	blendDesc.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;   // ソースのアルファ値をそのまま使用
	blendDesc.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_ZERO; // デスティネーションのアルファ値を無視
	blendDesc.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD; // アルファ値に対して加算操作を行う
	blendDesc.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL; // レンダーターゲットのカラーチャンネル書き込みマスク
	hr = sDevice->CreateBlendState(&blendDesc, &sBlendState[0]);
	if (FAILED(hr)) return hr;

	// ブレンド ステート生成 (アルファ ブレンド用)
	//blendDesc.AlphaToCoverageEnable = TRUE;
	blendDesc.RenderTarget[0].BlendEnable = TRUE;
	hr = sDevice->CreateBlendState(&blendDesc, &sBlendState[1]);
	if (FAILED(hr)) return hr;

	// ブレンド ステート生成 (加算合成用)
	blendDesc.RenderTarget[0].DestBlend = D3D11_BLEND_ONE;
	hr = sDevice->CreateBlendState(&blendDesc, &sBlendState[2]);
	if (FAILED(hr)) return hr;

	// ブレンド ステート生成 (減算合成用)
	blendDesc.RenderTarget[0].BlendOp = D3D11_BLEND_OP_REV_SUBTRACT;
	hr = sDevice->CreateBlendState(&blendDesc, &sBlendState[3]);
	if (FAILED(hr)) return hr;

	// ブレンド ステート生成 (乗算済みアルファ用)
	// Direct2Dは文字のRGBをアルファ値で乗算した状態で出力するため、
	// RGBへアルファを二重に掛けない合成式を使う。
	blendDesc.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
	blendDesc.RenderTarget[0].SrcBlend = D3D11_BLEND_ONE;
	blendDesc.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
	hr = sDevice->CreateBlendState(&blendDesc, &sBlendState[static_cast<int>(BlendState::PremultipliedAlpha)]);
	if (FAILED(hr)) return hr;

	// 次に別のブレンドステートを作る処理が増えても、従来の既定値を維持する。
	blendDesc.RenderTarget[0].SrcBlend = D3D11_BLEND_SRC_ALPHA;
	blendDesc.RenderTarget[0].DestBlend = D3D11_BLEND_ONE;

	SetBlendState(BlendState::AlphaBlend);

	// デプスステンシルステート設定
	{
		//ReadWriteの場合、深度テストを有効にし、描画したピクセルの深度値も書き込む
		D3D11_DEPTH_STENCIL_DESC depthStencilDesc{};
		depthStencilDesc.DepthEnable = TRUE;							//DepthEnable 深度テストを有効にする設定 深度テスト:描画するピクセルが既に描かれている物体より手前にあるか、奥にあるかを判定
		depthStencilDesc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;	//DepthWriteMask 描画したピクセルの深度値を、深度バッファへ書き込むかを設定 今回は書き込む
		depthStencilDesc.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;		//DepthFunc どのような条件なら深度テストを通過させるかを指定
		depthStencilDesc.StencilEnable = FALSE;							//StencilEnable  ステンシルバッファは画面上の各ピクセルに番号やマスクを記録して、特定の範囲だけ描画するために使う

		hr = sDevice->CreateDepthStencilState(&depthStencilDesc, &sDepthStates[static_cast<int>(DepthState::ReadWrite)]); 
		if (FAILED(hr)) return hr;

		//ReadOnlyの場合、深度テストを有効にするが、描画したピクセルの深度値は書き込まない
		depthStencilDesc.DepthEnable = TRUE;
		depthStencilDesc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
		hr = sDevice->CreateDepthStencilState(&depthStencilDesc, &sDepthStates[static_cast<int>(DepthState::ReadOnly)]); 
		if (FAILED(hr)) return hr;

		//Disabledの場合、深度テストを無効にする。
		// デバッグ表示やUI向け。既存の3D形状に隠されず、後続描画の深度判定にも影響を残さない。
		depthStencilDesc.DepthEnable = FALSE;
		depthStencilDesc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
		hr = sDevice->CreateDepthStencilState(&depthStencilDesc, &sDepthStates[static_cast<int>(DepthState::Disabled)]);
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
	hr = sDevice->CreateSamplerState(&smpDesc, &samplerState);
	if (FAILED(hr)) return hr;

	sDeviceContext->PSSetSamplers(0, 1, &samplerState);
	samplerState->Release();

	auto outlineRenderer = std::make_unique<OutlineRenderer>();
	hr = outlineRenderer->Init();
	if (FAILED(hr)) return hr;
	sOutlineRenderer = std::move(outlineRenderer);


	auto shadowRenderer = std::make_unique<ShadowRenderer>();
	hr = shadowRenderer->Init();

	if (FAILED(hr)) return hr;
	sShadowRenderer = std::move(shadowRenderer);

	return InitTextRendering();
}

void Renderer::DrawMeshOutline(const std::vector<Subset>& subsets, float width, const Color& color)
{
	if (sOutlineRenderer)
	{
		sOutlineRenderer->Draw(sDeviceContext, subsets, width, color);
	}
}

HRESULT Renderer::InitTextRendering()
{
	return TextRenderer::GetInstance().Init(sDevice);
}

/**
 * @brief ウィンドウごとのSwapChainと描画リソースを初期化する
 * @param width 初期クライアント領域の幅
 * @param height 初期クライアント領域の高さ
 * @param hWnd 描画先のウィンドウ
 * @return 初期化結果
 */
HRESULT Renderer::InitWindow(uint32_t width, uint32_t height, HWND hWnd)
{
	HRESULT hr = S_OK;

	mWidth = width;
	mHeight = height;

	////スワップチェーン作成
	DXGI_SWAP_CHAIN_DESC swapChainDesc{};
	swapChainDesc.BufferCount = 1; // バックバッファの数を1に設定（ダブルバッファリング）
	swapChainDesc.BufferDesc.Width = width; // バッファの幅をウィンドウサイズに合わせる
	swapChainDesc.BufferDesc.Height = height; // バッファの高さをウィンドウサイズに合わせる
	swapChainDesc.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM; // バッファのピクセルフォーマットを設定
	// リフレッシュレートを設定（Hz）。排他フルスクリーンでだけ使われ、ウィンドウモードの描画の速さはFrameRateSettingsで決まる
	swapChainDesc.BufferDesc.RefreshRate.Numerator = 60;
	swapChainDesc.BufferDesc.RefreshRate.Denominator = 1;
	swapChainDesc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT; // バッファの使用用途を設定
	swapChainDesc.OutputWindow = hWnd; // スワップチェーンのターゲットウィンドウを設定
	swapChainDesc.SampleDesc.Count = 1; // マルチサンプリングの設定（アンチエイリアスのサンプル数とクオリティ）
	swapChainDesc.SampleDesc.Quality = 0; //同上
	swapChainDesc.Windowed = TRUE; // ウィンドウモード（フルスクリーンではなく、ウィンドウモードで実行）


	// Factory経由でSwapChainを作る。サンプルのままだと個別にswapchainが作れないため
	IDXGIDevice* dxgiDevice;
	sDevice->QueryInterface(__uuidof(IDXGIDevice), (void**)&dxgiDevice);

	IDXGIAdapter* adapter;
	dxgiDevice->GetAdapter(&adapter);

	IDXGIFactory* factory;
	adapter->GetParent(__uuidof(IDXGIFactory), (void**)&factory);

	hr = factory->CreateSwapChain(sDevice, &swapChainDesc, &mSwapChain);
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
	hr = CreateRenderAndDepthResources(width, height);
	if (FAILED(hr)) return hr;


	// 定数バッファ生成
	D3D11_BUFFER_DESC bufferDesc{};
	bufferDesc.ByteWidth = sizeof(DirectX::SimpleMath::Matrix);
	bufferDesc.Usage = D3D11_USAGE_DEFAULT;
	bufferDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
	bufferDesc.CPUAccessFlags = 0;
	bufferDesc.MiscFlags = 0;
	bufferDesc.StructureByteStride = sizeof(float);

	hr = sDevice->CreateBuffer(&bufferDesc, NULL, &mWorldBuffer);
	if (FAILED(hr)) return hr;

	hr = sDevice->CreateBuffer(&bufferDesc, NULL, &mViewBuffer);
	if (FAILED(hr)) return hr;

	hr = sDevice->CreateBuffer(&bufferDesc, NULL, &mProjectionBuffer);
	if (FAILED(hr)) return hr;

	//ライト用定数バッファ作成
	if (!CreateConstantBuffer(sizeof(LightConstantBuffer),&mLightConstantBuffer))
	{
		return E_FAIL;
	}	

	//UI用定数バッファ作成
	if (!CreateConstantBuffer(sizeof(UIScreenConstantBuffer), &mUIScreenConstantBuffer))
	{
		return E_FAIL;
	}

	//ポストプロセス作成と初期化
	mPostProcess = std::make_unique<PostProcess>();
	if (!mPostProcess->Init())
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
HRESULT Renderer::CreateRenderAndDepthResources(uint32_t width, uint32_t height)
{
	//レンダーターゲットビュー作成
	ID3D11Texture2D* renderTarget{};
	HRESULT hr = mSwapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), (LPVOID*)&renderTarget);
	if (FAILED(hr)) return hr;

	if (renderTarget != nullptr)hr = sDevice->CreateRenderTargetView(renderTarget, NULL, &mBackBufferRenderTargetView);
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

	hr = sDevice->CreateTexture2D(&textureDesc, NULL, &depthStencile);
	if (FAILED(hr)) return hr;

	//デプスステンシルビュー作成
	D3D11_DEPTH_STENCIL_VIEW_DESC depthStencilViewDesc{};
	depthStencilViewDesc.Format = textureDesc.Format;		//デプスステンシルバッファのフォーマットを設定
	depthStencilViewDesc.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;	//ビューの次元を2Dテクスチャとして設定（2Dテクスチャ用のデプスステンシルビュー）
	depthStencilViewDesc.Flags = 0; // 特別なフラグは設定しない（デフォルトの動作）

	hr = sDevice->CreateDepthStencilView(depthStencile, &depthStencilViewDesc, &mDepthStencilView);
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

	HRESULT hr = sDevice->CreateTexture2D(&textureDesc,nullptr,&mSceneTexture);

	if (FAILED(hr))
	{
		return hr;
	}

	hr = sDevice->CreateRenderTargetView(
		mSceneTexture,
		nullptr,
		&mSceneRenderTargetView);

	if (FAILED(hr))
	{
		return hr;
	}

	hr = sDevice->CreateShaderResourceView(
		mSceneTexture,
		nullptr,
		&mSceneShaderResourceView);

	return hr;
}

/**
 * @brief ウィンドウサイズに合わせて作成したリソースを解放する
 *
 * リサイズ時の作り直しとウィンドウの終了処理で、解放するリソースをそろえるために共通化している。
 */
void Renderer::ReleaseSizeDependentResources()
{
	// コピーは次にガラスを描くときに新しいサイズで作り直される。
	SAFE_RELEASE(mSceneColorCopyView);
	SAFE_RELEASE(mSceneColorCopyTexture);
	SAFE_RELEASE(mSceneShaderResourceView);
	SAFE_RELEASE(mSceneRenderTargetView);
	SAFE_RELEASE(mSceneTexture);
	SAFE_RELEASE(mDepthStencilView);
	SAFE_RELEASE(mBackBufferRenderTargetView);
}

/**
 * @brief Win32のクライアント寸法に合わせて画面サイズ依存リソースを再生成する
 * @param newWidth 新しいクライアント領域の幅
 * @param newHeight 新しいクライアント領域の高さ
 * @return 再生成に成功した場合はS_OK
 */
HRESULT Renderer::ResizeWindow(int newWidth, int newHeight)
{
	if (!mSwapChain || newWidth <= 0 || newHeight <= 0 ||
		(mWidth == static_cast<uint32_t>(newWidth) && mHeight == static_cast<uint32_t>(newHeight)))
	{
		return S_OK;
	}

	const uint32_t previousWidth = mWidth;
	const uint32_t previousHeight = mHeight;

	// ResizeBuffersの前にバックバッファへの参照を外す。共有ContextのSamplerなどは維持する。
	sDeviceContext->OMSetRenderTargets(0, nullptr, nullptr);
	ID3D11ShaderResourceView* nullResource = nullptr;
	sDeviceContext->PSSetShaderResources(0, 1, &nullResource);
	sDeviceContext->Flush();	//Contextに溜まっているGPUコマンドをドライバへ送る
	ReleaseSizeDependentResources();	//古いサイズのリソースを解放

	//SwapChainが持っているBackBufferを新しいサイズに変更
	HRESULT hr = mSwapChain->ResizeBuffers(0, static_cast<UINT>(newWidth),
		static_cast<UINT>(newHeight), DXGI_FORMAT_UNKNOWN, 0);

	if (FAILED(hr))
	{
		CreateRenderAndDepthResources(previousWidth, previousHeight);
		return hr;
	}

	hr = CreateRenderAndDepthResources(static_cast<uint32_t>(newWidth),
		static_cast<uint32_t>(newHeight));
	if (FAILED(hr))
	{
		// 再生成が途中で失敗した場合、直前の描画寸法へ戻して描画を継続できるようにする。
		ReleaseSizeDependentResources();
		if (SUCCEEDED(mSwapChain->ResizeBuffers(0, previousWidth, previousHeight,
			DXGI_FORMAT_UNKNOWN, 0)))
		{
			CreateRenderAndDepthResources(previousWidth, previousHeight);
		}
		return hr;
	}

	mWidth = static_cast<uint32_t>(newWidth);
	mHeight = static_cast<uint32_t>(newHeight);
	D3D11_VIEWPORT viewport{};
	viewport.Width = static_cast<FLOAT>(mWidth);
	viewport.Height = static_cast<FLOAT>(mHeight);
	viewport.MinDepth = 0.0f;
	viewport.MaxDepth = 1.0f;
	sDeviceContext->RSSetViewports(1, &viewport);
	return S_OK;
}


//--------------------------------------------------------------------------------------
//ウィンドウの終了処理
//--------------------------------------------------------------------------------------
void Renderer::UninitWindow()
{
	//定数バッファの解放
	SAFE_RELEASE(mWorldBuffer);
	SAFE_RELEASE(mViewBuffer);
	SAFE_RELEASE(mProjectionBuffer);
	SAFE_RELEASE(mLightConstantBuffer);
	SAFE_RELEASE(mUIScreenConstantBuffer);

	mPostProcess.reset();

	ReleaseSizeDependentResources();
	SAFE_RELEASE(mSwapChain);


}

//--------------------------------------------------------------------------------------
//全体の終了処理static
//--------------------------------------------------------------------------------------
void Renderer::UninitDevice()
{
	// D3D11デバイスより先に文字描画基盤を解放する。
	TextRenderer::GetInstance().Uninit();
	// 共有シェーダーは旧デバイスの資源なので、デバイスを作り直しても再利用されないよう捨てる。
	Shader::ClearCache();

	if (sDeviceContext)
	{
		sDeviceContext->ClearState();

	}
	sShadowRenderer.reset();
	sOutlineRenderer.reset();

	for (int i = 0; i < static_cast<int>(EnumUtility::GetCount<DepthState>()); i++)
	{
		SAFE_RELEASE(sDepthStates[i]);
	}
	for (int i = 0; i < static_cast<int>(EnumUtility::GetCount<BlendState>()); i++)
	{
		SAFE_RELEASE(sBlendState[i]);
	}
	SAFE_RELEASE(sDeviceContext);
	SAFE_RELEASE(sDevice);
	sGPUName.clear();


	//ラスタライザを解放
	SAFE_RELEASE(sRasterizerSolid);
	SAFE_RELEASE(sRasterizerSolidNoCull);
	SAFE_RELEASE(sRasterizerWireframe);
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
	if (!sDeviceContext)
	{
		return;
	}

	//画面塗りつぶし色
	const float clearColor[4] = { 0.1f, 0.1f, 0.1f, 1.0f };

	// ビューポート設定
	// Shadow Passで設定された解像度のViewportを、Window描画用の大きさへ戻す。
	D3D11_VIEWPORT viewport{};
	viewport.Width = static_cast<FLOAT>(mWidth);   // ビューポートの幅
	viewport.Height = static_cast<FLOAT>(mHeight); // ビューポートの高さ
	viewport.MinDepth = 0.0f;                     // 深度範囲の最小値
	viewport.MaxDepth = 1.0f;                     // 深度範囲の最大値
	viewport.TopLeftX = 0.0f;                     // ビューポートの左上隅のX座標
	viewport.TopLeftY = 0.0f;                     // ビューポートの左上隅のY座標
	sDeviceContext->RSSetViewports(1, &viewport);

	//レンダーターゲットと深度バッファを設定する
	// Scene Passの描画先を明示し、ShadowMapのDSVが残った状態で描画しないようにする。
	sDeviceContext->OMSetRenderTargets(
		1,
		&mSceneRenderTargetView,
		mDepthStencilView);
	//ポストプロセスなどで描画先を切り替える場合も、Scene Pass開始時に元へ戻す。

	// Scene Passで共通する固定機能Stateを設定する。Mesh専用Stateは各Rendererが設定する。
	sDeviceContext->RSSetState(sRasterizerSolid);
	// 3D描画の前後関係を深度バッファで判定する
	SetDepthState(DepthState::ReadWrite);
	SetBlendState(BlendState::None);

	//ウィンドウごとに定数バッファを指定
	// 通常の3D頂点Shaderが共有する行列BufferをScene Pass開始時に再バインドする。
	sDeviceContext->VSSetConstantBuffers(0, 1, &mWorldBuffer);
	sDeviceContext->VSSetConstantBuffers(1, 1, &mViewBuffer);
	sDeviceContext->VSSetConstantBuffers(2, 1, &mProjectionBuffer);
	// 通常のPixel Shaderが参照するLight BufferもScene共通Stateとして再バインドする。
	sDeviceContext->PSSetConstantBuffers(3, 1, &mLightConstantBuffer);

	// ShadowRendererが保持するScene用リソースを、Shadow Passの実行結果に依存せず設定する。
	if (sShadowRenderer)
	{
		sShadowRenderer->BindSceneResources();
	}
	//else
	//{
	//	// Rendererだけが存在する初期化途中でも、前の描画で残ったShadow参照を使わない。
	//	ID3D11ShaderResourceView* nullResource = nullptr;
	//	ID3D11SamplerState* nullSampler = nullptr;
	//	ID3D11Buffer* nullBuffer = nullptr;
	//	sDeviceContext->PSSetShaderResources(
	//		ShadowBinding::ShadowMapTextureSlot,
	//		1,
	//		&nullResource);
	//	sDeviceContext->PSSetSamplers(
	//		ShadowBinding::ShadowSamplerSlot,
	//		1,
	//		&nullSampler);
	//	sDeviceContext->PSSetConstantBuffers(
	//		ShadowBinding::SceneLightConstantBufferSlot,
	//		1,
	//		&nullBuffer);
	//}

	// 前回のScene Passの景色をガラス越しに見せないよう、次の要求で必ずコピーし直す。
	mHasSceneColorCopy = false;

	//レンダーターゲットをクリアする
	// Passの開始時点で前フレームの色を残さない。
	sDeviceContext->ClearRenderTargetView(mSceneRenderTargetView, clearColor);
	//深度バッファをリセットする
	sDeviceContext->ClearDepthStencilView(
		mDepthStencilView,
		D3D11_CLEAR_DEPTH,
		1.0f,
		0);
}

//--------------------------------------------------------------------------------------
//描画終了
//--------------------------------------------------------------------------------------
void Renderer::DrawEnd(bool canWaitForVSync)
{
	// ダブルバッファの切り替えを行い画面を更新する。
	// 垂直同期が有効なら次の画面更新まで待ってから切り替え（SyncInterval 1）、
	// 無効なら待たずに切り替えて、モニターのリフレッシュレートを超えて描画できるようにする（SyncInterval 0）。
	// 呼び出し側が待たない指定をしたウィンドウは、垂直同期が有効でも待たない。
	// 複数のウィンドウがそれぞれ画面の更新を待つと、1フレームで待つ回数がウィンドウの数だけ増え、フレームレートが下がるため。
	const bool waitsForVSync = canWaitForVSync && FrameRateSettings::IsVSyncEnabled();
	mSwapChain->Present(waitsForVSync ? 1 : 0, 0);
}

//=============================================================================
// 深度書き込みの切り替え

//=============================================================================
void Renderer::SetDepthState(DepthState state)
{
	if (!sDeviceContext)
	{
		return;
	}

	const int index = static_cast<int>(state);

	sDeviceContext->OMSetDepthStencilState(sDepthStates[index],0);
}

//--------------------------------------------------------------------------------------
// 頂点シェーダーオブジェクトを生成する
//--------------------------------------------------------------------------------------
HRESULT Renderer::CreateVertexShader(ID3D11VertexShader** ppVertexShader, ID3D11InputLayout** ppVertexLayout, D3D11_INPUT_ELEMENT_DESC* pLayout, unsigned int numElements, const char* szFileName)
{
	void* shaderObject = nullptr;		//バイト列なのでvoid
	int shaderObjectSize = 0;

	//ファイルの拡張子に合わせてコンパイル
	HRESULT hr = CompileShader(szFileName,"main","vs_5_0",&shaderObject,&shaderObjectSize);
	std::unique_ptr<unsigned char[]> bytecode(static_cast<unsigned char*>(shaderObject));
	if (FAILED(hr)) return hr;

	//デバイスを使って頂点シェーダーを作成
	hr = sDevice->CreateVertexShader(shaderObject, shaderObjectSize, NULL, ppVertexShader);
	if (FAILED(hr)) return hr;

	//デバイスを使って頂点レイアウトを作成
	hr = sDevice->CreateInputLayout(pLayout, numElements, shaderObject, shaderObjectSize, ppVertexLayout);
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
	hr = sDevice->CreatePixelShader(shaderObject, shaderObjectSize, nullptr, ppPixelShader);
	if (FAILED(hr)) return hr;


	return S_OK;
}

HRESULT Renderer::CreateGeometryShader(ID3D11GeometryShader** geometryShader, const char* fileName)
{
	void* shaderObject = nullptr;
	int shaderObjectSize = 0;

	HRESULT hr = CompileShader(fileName, "main", "gs_5_0", &shaderObject, &shaderObjectSize);
	std::unique_ptr<unsigned char[]> bytecode(static_cast<unsigned char*>(shaderObject));
	if (FAILED(hr)) return hr;

	return sDevice->CreateGeometryShader(shaderObject, shaderObjectSize, nullptr, geometryShader);
}

//--------------------------------------------------------------------------------------
// シェーダーをファイル拡張子に合わせてコンパイル
// ビルド時に出力した最新のcsoがあれば読み込み、無いか古い場合だけHLSLを実行時にコンパイルする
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

	//ビルド時にコンパイルしたcsoファイルが最新なら開く
	// HLSLのコンパイルは1組で数百ミリ秒かかり、描画中に初めて作るとその場で止まる。
	// csoならバイナリを読むだけで済むので、どのタイミングで作っても止まらない。
	FILE* fp = nullptr;
	const bool isCompiledShaderUsable = IsCompiledShaderUpToDate(szFileName, csoFileName);
	int ret = isCompiledShaderUsable ? fopen_s(&fp, csoFileName, "rb") : 1;//rbでバイナリファイルとして読み込み専用で開く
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

	HRESULT hr = sDevice->CreateBuffer(&bd, &initData, pIndexBuffer);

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

	hr = sDevice->CreateBuffer(&bd, &initData, pVertexBuffer);	//バッファ生成

	if (FAILED(hr))
	{
		MessageBox(nullptr, "CreateBuffer(vertex buffer)error", "Error", MB_OK);
		return false;
	}
	return true;
}

//CPU書き込み不可能なコンスタントバッファを作成
bool Renderer::CreateConstantBuffer(unsigned int bytesize, ID3D11Buffer** pConstantBuffer, const void* initialData)
{
	//コンスタントバッファ生成
	D3D11_BUFFER_DESC bd;

	ZeroMemory(&bd, sizeof(bd));
	bd.Usage = D3D11_USAGE_DEFAULT;				//バッファ使用方法
	bd.ByteWidth = bytesize;					//バッファの大きさ
	bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;	//コンスタントバッファ
	bd.CPUAccessFlags = 0;						//CPUアクセス不要

	// Deviceの生成関数はスレッドをまたいで呼べるが、UpdateSubresourceは描画用コンテキストを使う。
	// 初期値は生成時に渡し、ワーカーから作成してもコンテキストに触れないようにする。
	D3D11_SUBRESOURCE_DATA initData{};
	initData.pSysMem = initialData;
	HRESULT hr = sDevice->CreateBuffer(&bd, initialData ? &initData : nullptr, pConstantBuffer);

	if (FAILED(hr))
	{
		MessageBox(nullptr, "CreateBuffer(constant buffer) error", "Error", MB_OK);
		return false;
	}
	return true;
}

HRESULT Renderer::CreateLinearClampSampler(ID3D11SamplerState** samplerState)
{
	D3D11_SAMPLER_DESC samplerDesc{};
	samplerDesc.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
	samplerDesc.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
	samplerDesc.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
	samplerDesc.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
	samplerDesc.ComparisonFunc = D3D11_COMPARISON_NEVER;
	samplerDesc.MinLOD = 0.0f;
	samplerDesc.MaxLOD = D3D11_FLOAT32_MAX;
	return sDevice->CreateSamplerState(&samplerDesc, samplerState);
}

//--------------------------------------------------------------------------------------
// ワールド行列を設定
//--------------------------------------------------------------------------------------
void Renderer::SetWorldMatrix(DirectX::SimpleMath::Matrix* worldMatrix)
{
	Matrix world;
	world = worldMatrix->Transpose();	//転置

	//ワールドぎょるえつをGPUに送る
	sDeviceContext->UpdateSubresource(mWorldBuffer, 0, NULL, &world, 0, 0);
}

//--------------------------------------------------------------------------------------
// ビュー行列を設定
//--------------------------------------------------------------------------------------
void Renderer::SetViewMatrix(Matrix* viewMatrix)
{
	// ビルボードをこのウィンドウのカメラへ向けられるよう、GPUへ送る前の行列を保持する。
	mViewMatrix = *viewMatrix;

	Matrix view;
	view = viewMatrix->Transpose(); // 転置

	// ビュー行列をGPU側へ送る
	sDeviceContext->UpdateSubresource(mViewBuffer, 0, NULL, &view, 0, 0);
}

//--------------------------------------------------------------------------------------
// プロジェクション行列を設定
//--------------------------------------------------------------------------------------
void Renderer::SetProjectionMatrix(Matrix* projectionMatrix)
{
	// 窓のぼかしを距離に合わせられるよう、GPUへ送る前の行列を保持する。
	mProjectionMatrix = *projectionMatrix;

	Matrix projection;
	projection = projectionMatrix->Transpose(); // 転置

	// プロジェクション行列をGPU側へ送る
	sDeviceContext->UpdateSubresource(mProjectionBuffer, 0, NULL, &projection, 0, 0);
}


void Renderer::SetLightData(const LightConstantBuffer& lightBuffer)
{
	sDeviceContext->UpdateSubresource(
		mLightConstantBuffer,
		0,
		nullptr,
		&lightBuffer,
		0,
		0
	);

	sDeviceContext->PSSetConstantBuffers(
		3,
		1,
		&mLightConstantBuffer
	);
}


void Renderer::ApplyPostProcess(bool applyEffects)
{
	// バックバッファへ切り替える
	sDeviceContext->OMSetRenderTargets(
		1,
		&mBackBufferRenderTargetView,
		nullptr);

	SetDepthState(DepthState::Disabled);
	SetBlendState(BlendState::None);

	// PostProcessのShader、頂点バッファを設定して描画
	mPostProcess->Draw(mSceneShaderResourceView, applyEffects);
}

void Renderer::DrawPostProcessDebugWindow()
{
	if (mPostProcess)
	{
		mPostProcess->DebugWindow();
	}
}

void Renderer::BeginGlassPass()
{
	// 背景の合成はシェーダー内で済ませるので、ブレンドせず不透明物体と同じ深度の扱いで描く。
	SetDepthState(DepthState::ReadWrite);
	SetBlendState(BlendState::None);
	// 板ポリゴンを廊下側からも部屋側からも見られるようにする。
	sDeviceContext->RSSetState(sRasterizerSolidNoCull);
}

void Renderer::EndGlassPass()
{
	sDeviceContext->RSSetState(sRasterizerSolid);
}

ID3D11ShaderResourceView* Renderer::GetSceneColorCopy()
{
	if (!sDevice || !sDeviceContext || !mSceneTexture)
	{
		return nullptr;
	}

	if (!mSceneColorCopyView)
	{
		D3D11_TEXTURE2D_DESC textureDesc{};
		mSceneTexture->GetDesc(&textureDesc);
		// 全段のミップを持たせ、ぼかしを広げてもサンプル数を増やさずに滑らかにする。
		// GenerateMipsはテクスチャをレンダーターゲットとして使うため、そのBindFlagも必要になる。
		textureDesc.MipLevels = 0;
		textureDesc.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
		textureDesc.MiscFlags = D3D11_RESOURCE_MISC_GENERATE_MIPS;
		if (FAILED(sDevice->CreateTexture2D(&textureDesc, nullptr, &mSceneColorCopyTexture)))
		{
			return nullptr;
		}
		if (FAILED(sDevice->CreateShaderResourceView(mSceneColorCopyTexture, nullptr, &mSceneColorCopyView)))
		{
			SAFE_RELEASE(mSceneColorCopyTexture);
			return nullptr;
		}
		mHasSceneColorCopy = false;
	}

	if (!mHasSceneColorCopy)
	{
		// ミップ段数が元と異なるのでCopyResourceは使えず、最上位の段だけをコピーして残りを生成する。
		sDeviceContext->CopySubresourceRegion(mSceneColorCopyTexture, 0, 0, 0, 0, mSceneTexture, 0, nullptr);
		sDeviceContext->GenerateMips(mSceneColorCopyView);
		mHasSceneColorCopy = true;
	}
	return mSceneColorCopyView;
}

void Renderer::BeginTransparentPass()
{
	// 不透明物体には遮られつつ、炎の黒い余白で後続の炎を遮蔽しないよう深度は読むだけにする。
	SetDepthState(DepthState::ReadOnly);
	// ビルボードの表裏に依存せず描画する。合成方式は各Componentが選ぶ。
	sDeviceContext->RSSetState(sRasterizerSolidNoCull);
}

void Renderer::EndTransparentPass()
{
	// Scene Passの既定値へ戻し、後続パスが炎の描画状態を引き継がないようにする。
	SetDepthState(DepthState::ReadWrite);
	SetBlendState(BlendState::None);
	sDeviceContext->RSSetState(sRasterizerSolid);
}

void Renderer::BeginWorldUIPass()
{
	// ポストプロセス後の画面へ、UIとして常に手前に重ねる。
	sDeviceContext->OMSetRenderTargets(
		1,
		&mBackBufferRenderTargetView,
		nullptr);

	// 見えているかどうかは描画前にRaycastで判定済みのため、深度による前後判定は行わない。
	// 深度で判定すると、近くから見下ろしたときにアイテム自身のモデルの縁にマーカーの一部が隠れる。
	SetDepthState(DepthState::Disabled);
	SetBlendState(BlendState::AlphaBlend);
	sDeviceContext->RSSetState(sRasterizerSolidNoCull);

	// ポストプロセスが頂点Shaderの定数バッファを差し替えても、カメラの行列で描画できるよう再設定する。
	sDeviceContext->VSSetConstantBuffers(0, 1, &mWorldBuffer);
	sDeviceContext->VSSetConstantBuffers(1, 1, &mViewBuffer);
	sDeviceContext->VSSetConstantBuffers(2, 1, &mProjectionBuffer);
}

void Renderer::EndWorldUIPass()
{
	// 両面描画のまま後続のデバッグ描画やUIへ進むと、半透明のコーンなどで裏面まで重ね塗りされる。
	sDeviceContext->RSSetState(sRasterizerSolid);
}

/**
 * @brief デバッグ描画用に描画先を戻す
 *
 */
void Renderer::BeginDrawDebugPass()
{
	sDeviceContext->OMSetRenderTargets(
		1,
		&mBackBufferRenderTargetView,
		mDepthStencilView);

	SetDepthState(DepthState::ReadOnly);
	SetBlendState(BlendState::AlphaBlend);
}

/**
 * @brief デバッグ描画用に描画先を戻す
 *
 */
void Renderer::BeginUIPass()
{
	sDeviceContext->OMSetRenderTargets(
		1,
		&mBackBufferRenderTargetView,
		nullptr);

	SetDepthState(DepthState::Disabled);
	SetBlendState(BlendState::AlphaBlend);


	//現在のウィンドウサイズをGPUへ送る
	UIScreenConstantBuffer screenBuffer{};
	screenBuffer.screenWidth = static_cast<float>(mWidth);
	screenBuffer.screenHeight = static_cast<float>(mHeight);

	//定数バッファの中身を更新
	sDeviceContext->UpdateSubresource(
		mUIScreenConstantBuffer,
		0,
		nullptr,
		&screenBuffer,
		0,
		0);

	//UI用定数バッファをVSにセット
	sDeviceContext->VSSetConstantBuffers(0,1,&mUIScreenConstantBuffer);
}
