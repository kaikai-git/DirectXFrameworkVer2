#include "Renderer.h"



//--------------------------------------------------------------------------------------
//初期化処理
//--------------------------------------------------------------------------------------
HRESULT Renderer::Init()
{
	HRESULT hr = S_OK;

	//// デバイス、スワップチェーン作成
	//DXGI_SWAP_CHAIN_DESC swapChainDesc{};
	//swapChainDesc.BufferCount = 1; // バックバッファの数を1に設定（ダブルバッファリング）
	//swapChainDesc.BufferDesc.Width = Application::GetWidth(); // バッファの幅をウィンドウサイズに合わせる
	//swapChainDesc.BufferDesc.Height = Application::GetHeight(); // バッファの高さをウィンドウサイズに合わせる
	//swapChainDesc.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM; // バッファのピクセルフォーマットを設定
	//swapChainDesc.BufferDesc.RefreshRate.Numerator = 60; // リフレッシュレートを設定（Hz）
	//swapChainDesc.BufferDesc.RefreshRate.Denominator = 1;
	//swapChainDesc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT; // バッファの使用用途を設定
	//swapChainDesc.OutputWindow = Application::GetWindow(); // スワップチェーンのターゲットウィンドウを設定
	//swapChainDesc.SampleDesc.Count = 1; // マルチサンプリングの設定（アンチエイリアスのサンプル数とクオリティ）
	//swapChainDesc.SampleDesc.Quality = 0; //同上
	//swapChainDesc.Windowed = TRUE; // ウィンドウモード（フルスクリーンではなく、ウィンドウモードで実行）

	//// デバイスとスワップチェインを同時に作成する関数の呼び出し
	//hr = D3D11CreateDeviceAndSwapChain(NULL,
	//	D3D_DRIVER_TYPE_HARDWARE, // ドライバータイプ(ハードウェアGPUを使用)
	//	NULL,               // ソフトウェアラスタライザを指定しないのでNULL
	//	0,                  // フラグ（D3D11_CREATE_DEVICE_DEBUGなど） 0は何も指定しない
	//	NULL,               // 機能レベルの配列。NULLならデフォルトの機能レベルセットが使われる
	//	0,                  // 機能レベルの配列の要素数(NULLなら0でOK)
	//	D3D11_SDK_VERSION,  // SDKのバージョン 常に「D3D11_SDK_VERSION」を指定
	//	&swapChainDesc,     // スワップチェーンの設定構造体へのポインタ
	//	&m_pSwapChain,      // 作成されたスワップチェーンを受け取るポインタ
	//	&m_pDevice,	        // 作成されたデバイスを受け取るポインタ
	//	&m_FeatureLevel,    // 作成されたデバイスの機能レベルを受け取る変数へのポインタ
	//	&m_pDeviceContext); // 作成されたデバイスコンテキストを受け取るポインタ
	//if (FAILED(hr)) return hr;

	//// レンダーターゲットビュー・デプスステンシルバッファ・デプスステンシルビュー作成
	//hr = CreateRenderAndDepthResources();
	//if (FAILED(hr)) return hr;

	//// ビューポート設定
	//D3D11_VIEWPORT viewport{};
	//viewport.Width = (FLOAT)Application::GetWidth();   // ビューポートの幅
	//viewport.Height = (FLOAT)Application::GetHeight(); // ビューポートの高さ
	//viewport.MinDepth = 0.0f;                          // 深度範囲の最小値
	//viewport.MaxDepth = 1.0f;                          // 深度範囲の最大値
	//viewport.TopLeftX = 0;                             // ビューポートの左上隅のX座標
	//viewport.TopLeftY = 0;                             // ビューポートの左上隅のY座標）
	//m_pDeviceContext->RSSetViewports(1, &viewport);

	return hr;
}