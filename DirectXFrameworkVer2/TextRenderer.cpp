#include "TextRenderer.h"

#include <dxgi.h>

// Windows SDKに含まれるDirect2D・DirectWriteのライブラリをリンクする。
#pragma comment(lib, "d2d1.lib")
#pragma comment(lib, "dwrite.lib")

using Microsoft::WRL::ComPtr;

HRESULT TextRenderer::Initialize(ID3D11Device* device)
{
    // 接続先がない場合は、Direct2DのDeviceを作成できない。
    if (!device)
    {
        return E_INVALIDARG;
    }

    // 現在の基盤は、アプリ全体で1つのD3D11デバイスを使う前提
    if (IsInitialized())
    {
        return S_FALSE;
    }

    // 途中で失敗しても自動解放されるように、
    // まずローカル変数へ作成する。
    // メンバーへは最後にまとめて保持し、部分的な初期化状態を残さない。
    ComPtr<IDWriteFactory> writeFactory;
    ComPtr<ID2D1Factory1> d2dFactory;
    ComPtr<ID2D1Device> d2dDevice;
    ComPtr<ID2D1DeviceContext> d2dContext;
    ComPtr<IDXGIDevice> dxgiDevice;

    // DirectWriteのFactoryを作成
    // SHAREDは、プロセス内でフォントのキャッシュなどを共有する指定。
    // __uuidofは取得するインターフェースのID、GetAddressOf()は結果の格納先。
    // このAPIの出力引数はIUnknown**なので、要求された型へキャストして渡す。
    HRESULT hr = DWriteCreateFactory(
        DWRITE_FACTORY_TYPE_SHARED,
        __uuidof(IDWriteFactory),
        reinterpret_cast<IUnknown**>(
            writeFactory.GetAddressOf())
    );

    if (FAILED(hr))
    {
        return hr;
    }

    // Direct2DのFactoryを作成
    // ゼロ初期化により、デバッグ出力などのオプションは既定値を使う。
    D2D1_FACTORY_OPTIONS factoryOptions{};

    // SINGLE_THREADEDを指定するため、共有Contextを複数スレッドから同時に操作しない。
    hr = D2D1CreateFactory(
        D2D1_FACTORY_TYPE_SINGLE_THREADED,
        __uuidof(ID2D1Factory1),
        &factoryOptions,
        reinterpret_cast<void**>(
            d2dFactory.GetAddressOf())
    );

    if (FAILED(hr))
    {
        return hr;
    }

    // 既存のD3D11デバイスからDXGIの窓口を取得
    // 新しいGPUデバイスを作るのではなく、同じデバイスの別インターフェースを取得する。
    // IID_PPV_ARGSは、格納先の型からインターフェースIDと出力引数を組み立てる。
    hr = device->QueryInterface(
        IID_PPV_ARGS(dxgiDevice.GetAddressOf())
    );

    if (FAILED(hr))
    {
        return hr;
    }

    // 同じGPUデバイスを使うDirect2D Deviceを作成
    // 後でD3D11の文字用テクスチャをDirect2Dの描画先にするための接続。
    hr = d2dFactory->CreateDevice(
        dxgiDevice.Get(),
        d2dDevice.GetAddressOf()
    );

    if (FAILED(hr))
    {
        return hr;
    }

    // Direct2Dの描画命令を出すContextを作成
    // この段階では描画先が未設定。実際の描画前にSetTarget()で設定する。
    hr = d2dDevice->CreateDeviceContext(
        D2D1_DEVICE_CONTEXT_OPTIONS_NONE,
        d2dContext.GetAddressOf()
    );

    if (FAILED(hr))
    {
        return hr;
    }

    // すべて成功してからメンバーへ保持する。
    // ComPtrの代入で参照が保持されるため、ローカル変数の破棄後も利用できる。
    mWriteFactory = writeFactory;
    mD2DFactory = d2dFactory;
    mD2DDevice = d2dDevice;
    mD2DContext = d2dContext;

    return S_OK;
}

void TextRenderer::Shutdown()
{
    if (mD2DContext)
    {
        // 後で設定する文字テクスチャへの参照も解除する。
        mD2DContext->SetTarget(nullptr);
    }

    // 利用する側のContextから順に参照を解放する。
    // Reset()は保持していた参照を解放し、ComPtrを空にする。
    mD2DContext.Reset();
    mD2DDevice.Reset();
    mD2DFactory.Reset();
    mWriteFactory.Reset();
}
