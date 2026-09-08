#include "TextRenderer.h"

#include <dxgi.h>
#include <d2d1_1helper.h>
#include <cmath>
#include <limits>
#include <utility>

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
    mD3DDevice = device;
    mWriteFactory = writeFactory;
    mD2DFactory = d2dFactory;
    mD2DDevice = d2dDevice;
    mD2DContext = d2dContext;

    return S_OK;
}

//DirectWriteで文字レイアウトを作り、Direct2Dで文字をD3D11テクスチャへ描画し、
// そのテクスチャをDirectX11のPixel Shaderから使える ShaderResourceView として返す
HRESULT TextRenderer::CreateTextTexture(
    const std::wstring& text,
    UINT width,
    UINT height,
    TextTexture& output,
    const TextRenderSettings& settings)
{
    if (!IsInitialized())
    {
        return E_UNEXPECTED;
    }

    //色が正常か確認するラムダ
    const auto isColorChannelValid = [](float value)
    {
        return std::isfinite(value) && value >= 0.0f && value <= 1.0f;
    };

    //色が正常か確認するラムダ
    if (width == 0 || height == 0 ||
        width > mD2DContext->GetMaximumBitmapSize() ||
        height > mD2DContext->GetMaximumBitmapSize() ||
        text.size() > (std::numeric_limits<UINT32>::max)() ||
        settings.fontFamily.empty() ||
        !std::isfinite(settings.fontSize) || settings.fontSize <= 0.0f ||
        !isColorChannelValid(settings.color.r) ||
        !isColorChannelValid(settings.color.g) ||
        !isColorChannelValid(settings.color.b) ||
        !isColorChannelValid(settings.color.a))
    {
        return E_INVALIDARG;
    }

    // DirectWriteでフォント設定を作る
    ComPtr<IDWriteTextFormat> format;
    HRESULT hr = mWriteFactory->CreateTextFormat(
        settings.fontFamily.c_str(), 
        nullptr,
        DWRITE_FONT_WEIGHT_NORMAL,  //通常の太さ
        DWRITE_FONT_STYLE_NORMAL,   //イタリックではない
		DWRITE_FONT_STRETCH_NORMAL, //通常の幅
        settings.fontSize,          //文字サイズ
        L"ja-jp",                   //日本語ロケール
        format.GetAddressOf());
    if (FAILED(hr)) return hr;

    //幅からはみ出した文字を次の行に折り返す
    hr = format->SetWordWrapping(DWRITE_WORD_WRAPPING_WRAP);
    if (FAILED(hr)) return hr;

    //TextLayoutを作成 Textlayout : 実際の文字列をどこにどう配置するか計算した結果
    ComPtr<IDWriteTextLayout> layout;
    hr = mWriteFactory->CreateTextLayout(
        text.c_str(),
        static_cast<UINT32>(text.size()),
        format.Get(),
        static_cast<float>(width), 
        static_cast<float>(height),
        layout.GetAddressOf());
    if (FAILED(hr)) return hr;

    // Direct2Dの描画先とD3D11のシェーダー入力を兼ねるGPUテクスチャ
    D3D11_TEXTURE2D_DESC desc{};
    desc.Width = width;
    desc.Height = height;
    desc.MipLevels = 1;
    desc.ArraySize = 1;
    desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;


    //Texture生成
    ComPtr<ID3D11Texture2D> texture;
    hr = mD3DDevice->CreateTexture2D(&desc, nullptr, texture.GetAddressOf());
    if (FAILED(hr)) return hr;

    //ShaderResourceViewを作る
        //これでTextureをPixel Shaderから、 Texture2D g_texture; として読めるようになる

    TextTexture result;
    hr = mD3DDevice->CreateShaderResourceView(
        texture.Get(), nullptr, result.shaderResourceView.GetAddressOf());
    if (FAILED(hr)) return hr;

    // 同じテクスチャをDXGI経由でDirect2DのBitmapとして扱う。
    ComPtr<IDXGISurface> surface;
    hr = texture.As(&surface);
    if (FAILED(hr)) return hr;

    const auto bitmapProperties = 
        D2D1::BitmapProperties1
        (
        D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW,   
        D2D1::PixelFormat(desc.Format, D2D1_ALPHA_MODE_PREMULTIPLIED),
        96.0f, 96.0f
        );

    ComPtr<ID2D1Bitmap1> bitmap;
    hr = mD2DContext->CreateBitmapFromDxgiSurface(
        surface.Get(), &bitmapProperties, bitmap.GetAddressOf());
    if (FAILED(hr)) return hr;

    ComPtr<ID2D1SolidColorBrush> brush;
    hr = mD2DContext->CreateSolidColorBrush(settings.color, brush.GetAddressOf());
    if (FAILED(hr)) return hr;

    // 共有Contextの変換・アンチエイリアス・単位などを保存する。
    // 描画先とDPIはDrawingStateBlockに含まれないため別途退避する。
    ComPtr<ID2D1DrawingStateBlock1> previousState;
    hr = mD2DFactory->CreateDrawingStateBlock(
        nullptr, nullptr, previousState.GetAddressOf());
    if (FAILED(hr)) return hr;


    ComPtr<ID2D1Image> previousTarget;
    mD2DContext->GetTarget(previousTarget.GetAddressOf());

    float previousDpiX = 96.0f;
    float previousDpiY = 96.0f;
    mD2DContext->GetDpi(&previousDpiX, &previousDpiY);
    mD2DContext->SaveDrawingState(previousState.Get());

    mD2DContext->SetTarget(bitmap.Get());
    mD2DContext->SetDpi(96.0f, 96.0f);
    mD2DContext->SetUnitMode(D2D1_UNIT_MODE_DIPS);
    mD2DContext->SetPrimitiveBlend(D2D1_PRIMITIVE_BLEND_SOURCE_OVER);
    mD2DContext->SetTransform(D2D1::Matrix3x2F::Identity());
    // 透明背景へ合成する文字はClearTypeではなくグレースケールで描く。
    mD2DContext->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);

    //Direct2Dの描画開始
    mD2DContext->BeginDraw();
    mD2DContext->Clear(D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.0f));

    //実際に文字を書く
    mD2DContext->DrawTextLayout(
        D2D1::Point2F(0.0f, 0.0f), layout.Get(), brush.Get(), D2D1_DRAW_TEXT_OPTIONS_CLIP);
    // 描画エラーはEndDrawで報告される。失敗してもContextの状態は戻す。
    hr = mD2DContext->EndDraw();

    mD2DContext->SetTarget(previousTarget.Get());
    mD2DContext->SetDpi(previousDpiX, previousDpiY);
    mD2DContext->RestoreDrawingState(previousState.Get());
    if (FAILED(hr)) return hr;

    // SRVがテクスチャを保持するので、ローカルのtextureが破棄されても表示できる。
    result.width = width;
    result.height = height;
    output = std::move(result);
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
    mD3DDevice.Reset();
}
