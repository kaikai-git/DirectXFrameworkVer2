#include "../DirectXFrameworkVer2/Source/System/Render/Text/TextRenderer.h"
#include <d2d1_1helper.h>
#include <iostream>
#include <limits>
#include <stdexcept>

using Microsoft::WRL::ComPtr;

static void Require(bool condition, const char* message)
{
    if (!condition) throw std::runtime_error(message);
}

// GPUの描画結果を読み戻し、文字のピクセルと透明背景、乗算済みアルファを確認する。
static void CheckPixels(ID3D11Device* device, const TextTexture& result,
    bool expectText, unsigned int maxAlpha = 255)
{
    ComPtr<ID3D11Resource> resource;
    result.shaderResourceView->GetResource(resource.GetAddressOf());
    ComPtr<ID3D11Texture2D> texture;
    Require(SUCCEEDED(resource.As(&texture)), "Result must be a texture");

    D3D11_TEXTURE2D_DESC desc{};
    texture->GetDesc(&desc);
    Require(desc.Width == result.width && desc.Height == result.height, "Size mismatch");
    Require(desc.Format == DXGI_FORMAT_B8G8R8A8_UNORM, "Unexpected texture format");
    desc.Usage = D3D11_USAGE_STAGING;
    desc.BindFlags = 0;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    ComPtr<ID3D11Texture2D> staging;
    Require(SUCCEEDED(device->CreateTexture2D(&desc, nullptr, staging.GetAddressOf())), "Staging creation failed");
    ComPtr<ID3D11DeviceContext> context;
    device->GetImmediateContext(context.GetAddressOf());
    context->CopyResource(staging.Get(), texture.Get());
    D3D11_MAPPED_SUBRESOURCE mapped{};
    Require(SUCCEEDED(context->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped)), "Readback failed");

    size_t visible = 0;
    size_t transparent = 0;
    bool validAlpha = true;
    for (UINT y = 0; y < desc.Height; ++y)
    {
        const unsigned char* row = static_cast<const unsigned char*>(mapped.pData) + y * mapped.RowPitch;
        for (UINT x = 0; x < desc.Width; ++x)
        {
            const unsigned char* pixel = row + x * 4;
            if (pixel[3] != 0) ++visible;
            else ++transparent;
            validAlpha = validAlpha && pixel[3] <= maxAlpha &&
                pixel[0] <= pixel[3] && pixel[1] <= pixel[3] && pixel[2] <= pixel[3];
        }
    }
    context->Unmap(staging.Get(), 0);
    Require(validAlpha, "Invalid premultiplied alpha");
    Require(transparent > 0, "Missing transparent background");
    Require(expectText ? visible > 0 : visible == 0, "Unexpected text pixel count");
}

int main()
{
    TextRenderer& renderer = TextRenderer::GetInstance();
    try
    {
        TextTexture output;
        Require(renderer.CreateTextTexture(L"test", 256, 128, output) == E_UNEXPECTED,
            "Uninitialized call must fail");
        Require(renderer.Init(nullptr) == E_INVALIDARG, "Null device must fail");

        // ウィンドウを開かず、ソフトウェアデバイスで実際のDirect2D描画を検証する。
        ComPtr<ID3D11Device> device;
        Require(SUCCEEDED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr,
            D3D11_CREATE_DEVICE_BGRA_SUPPORT, nullptr, 0, D3D11_SDK_VERSION,
            device.GetAddressOf(), nullptr, nullptr)), "WARP device creation failed");
        Require(renderer.Init(device.Get()) == S_OK, "Initialization failed");
        Require(renderer.Init(device.Get()) == S_FALSE, "Repeated initialization failed");
        Require(renderer.IsFontFamilyAvailable(L"DotGothic16"),
            "Asset font family was not registered");

        ID2D1DeviceContext* d2d = renderer.GetD2DContext();
        const D2D1::Matrix3x2F transform = D2D1::Matrix3x2F::Translation(20.0f, 30.0f);
        d2d->SetTransform(transform);
        d2d->SetDpi(144.0f, 192.0f);
        d2d->SetUnitMode(D2D1_UNIT_MODE_PIXELS);
        d2d->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_ALIASED);
        Require(SUCCEEDED(renderer.CreateTextTexture(L"Hello\n\u3053\u3093\u306b\u3061\u306f", 512, 160, output)),
            "Text texture creation failed");
        CheckPixels(device.Get(), output, true);

        D2D1_MATRIX_3X2_F restored{};
        d2d->GetTransform(&restored);
        float dpiX = 0, dpiY = 0;
        d2d->GetDpi(&dpiX, &dpiY);
        ComPtr<ID2D1Image> target;
        d2d->GetTarget(target.GetAddressOf());
        Require(restored._31 == 20.0f && restored._32 == 30.0f && dpiX == 144.0f && dpiY == 192.0f &&
            d2d->GetUnitMode() == D2D1_UNIT_MODE_PIXELS &&
            d2d->GetTextAntialiasMode() == D2D1_TEXT_ANTIALIAS_MODE_ALIASED && !target,
            "Shared context state was not restored");

        ID3D11ShaderResourceView* previous = output.shaderResourceView.Get();
        Require(renderer.CreateTextTexture(L"bad", 0, 128, output) == E_INVALIDARG &&
            output.shaderResourceView.Get() == previous, "Failure must preserve previous result");
        TextRenderSettings settings;
        settings.fontSize = std::numeric_limits<float>::quiet_NaN();
        Require(renderer.CreateTextTexture(L"bad", 128, 128, output, settings) == E_INVALIDARG,
            "NaN font size must fail");

        settings.fontSize = 24.0f;
        settings.color = { 0.8f, 0.3f, 0.1f, 0.5f };
        Require(SUCCEEDED(renderer.CreateTextTexture(L"Alpha", 200, 80, output, settings)),
            "Colored text creation failed");
        CheckPixels(device.Get(), output, true, 128);
        Require(SUCCEEDED(renderer.CreateTextTexture(L"", 64, 64, output)), "Empty text creation failed");
        CheckPixels(device.Get(), output, false);

        output = {};
        renderer.Uninit();
        renderer.Uninit();
        Require(!renderer.IsInitialized(), "Shutdown failed");
        Require(renderer.Init(device.Get()) == S_OK, "Reinitialization failed");
        renderer.Uninit();
        std::cout << "PASS: text pixels, transparency, alpha, resize, validation, context state, lifecycle\n";
        return 0;
    }
    catch (const std::exception& error)
    {
        renderer.Uninit();
        std::cerr << "FAIL: " << error.what() << '\n';
        return 1;
    }
}
