#include "TextureMipSmoke/Renderer.h"
#include "Texture.h"
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#include <fstream>
#include <iostream>
#include <vector>
#include <stdexcept>

/** @brief 条件不一致をテスト失敗として報告する。 */
void Require(bool ok, const char* message) { if (!ok) throw std::runtime_error(message); }

/**
 * @brief 本番のSetGPUで設定したSRVを取得し、最小ミップのピクセルまで確認する
 * @param texture 検証する読み込み済みテクスチャ
 */
void VerifyMipChain(Texture& texture)
{
    texture.SetGPU();
    ComPtr<ID3D11ShaderResourceView> view;
    Renderer::sContext->PSGetShaderResources(0, 1, view.GetAddressOf());
    Require(view != nullptr, "SetGPU did not bind a texture");
    ComPtr<ID3D11Resource> resource;
    view->GetResource(resource.GetAddressOf());
    ComPtr<ID3D11Texture2D> image;
    Require(SUCCEEDED(resource.As(&image)), "Resource is not a 2D texture");
    D3D11_TEXTURE2D_DESC desc{}; image->GetDesc(&desc);
    UINT expected = 1;
    // 縦横が異なる画像でも、大きい辺が1になるまで縮小レベルを必要とする。
    for (UINT size = (desc.Width > desc.Height ? desc.Width : desc.Height); size > 1; size >>= 1) ++expected;
    Require(desc.MipLevels == expected, "Incomplete mip chain");
    D3D11_TEXTURE2D_DESC readback{};
    readback.Width = readback.Height = readback.MipLevels = readback.ArraySize = 1;
    readback.Format = desc.Format; readback.SampleDesc.Count = 1;
    readback.Usage = D3D11_USAGE_STAGING; readback.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    ComPtr<ID3D11Texture2D> staging;
    Require(SUCCEEDED(Renderer::sDevice->CreateTexture2D(&readback, nullptr, staging.GetAddressOf())), "Readback allocation failed");
    // 最小レベルをCPUへ戻し、レベルの確保だけでなく生成も完了したかを確認する。
    Renderer::sContext->CopySubresourceRegion(staging.Get(), 0, 0, 0, 0, image.Get(), desc.MipLevels - 1, nullptr);
    D3D11_MAPPED_SUBRESOURCE mapped{};
    Require(SUCCEEDED(Renderer::sContext->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped)), "Readback failed");
    const unsigned char* pixels = static_cast<const unsigned char*>(mapped.pData);
    bool initialized = pixels[3] > 0 && (pixels[0] + pixels[1] + pixels[2]) > 0;
    Renderer::sContext->Unmap(staging.Get(), 0);
    Require(initialized, "Smallest mip is uninitialized");
    std::cout << "Mip chain PASS: " << desc.Width << "x" << desc.Height << " levels=" << desc.MipLevels << "\n";
}

/**
 * @brief ファイルとメモリの両読み込み経路をD3D11 WARPで検証する
 * @param argc 引数数
 * @param argv テスト画像のパスを指定する
 * @return 全検証に成功した場合0
 */
int main(int argc, char** argv)
{
    try
    {
        Require(argc == 2, "Expected PNG path");
        ComPtr<ID3D11Device> device; ComPtr<ID3D11DeviceContext> context;
        Require(SUCCEEDED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, device.GetAddressOf(), nullptr, context.GetAddressOf())), "WARP device failed");
        Renderer::sDevice = device.Get(); Renderer::sContext = context.Get();
        Texture fromFile; Require(fromFile.Load(argv[1]), "File load failed"); VerifyMipChain(fromFile);
        std::ifstream input(argv[1], std::ios::binary);
        std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
        Texture fromMemory; Require(fromMemory.LoadFromMemory(bytes.data(), static_cast<int>(bytes.size())), "Memory load failed"); VerifyMipChain(fromMemory);
        Require(!fromMemory.LoadFromMemory(nullptr, 0), "Null data was accepted");
        const unsigned char invalid[] = {1, 2, 3};
        Require(!fromMemory.LoadFromMemory(invalid, 3), "Invalid data was accepted");
        VerifyMipChain(fromMemory);
        context->ClearState();
        std::cout << "TEXTURE_MIP_SMOKE_PASS\n"; return 0;
    }
    catch (const std::exception& error) { std::cerr << error.what() << "\n"; return 1; }
}
