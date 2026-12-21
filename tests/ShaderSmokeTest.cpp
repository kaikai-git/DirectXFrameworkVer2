#include "Renderer.h"
#include "Shader.h"
#include "PostProcess/PostProcess.h"
#include <crtdbg.h>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <cstring>

static void Require(bool condition, const char* message)
{
    if (!condition) throw std::runtime_error(message);
}

static ComPtr<ID3DBlob> Compile(const char* source, const char* profile)
{
    ComPtr<ID3DBlob> code, errors;
    Require(SUCCEEDED(D3DCompile(source, std::strlen(source), nullptr, nullptr, nullptr,
        "main", profile, 0, 0, &code, &errors)), "Fixture compilation failed");
    return code;
}

int main()
{
    const std::filesystem::path originalDirectory = std::filesystem::current_path();
    try
    {
        Require(SUCCEEDED(Renderer::InitDevice()), "Device initialization failed");
        const std::filesystem::path fixtureDirectory = originalDirectory / "../x64/ShaderSmokeTest/fixtures";
        std::filesystem::create_directories(fixtureDirectory / "Shader/PostProcess");
        Microsoft::WRL::ComPtr<ID3DBlob> vs = Compile("float4 main(float3 p : POSITION) : SV_POSITION { return float4(p, 1); }", "vs_5_0");
        Microsoft::WRL::ComPtr<ID3DBlob> ps = Compile("float4 main() : SV_TARGET { return float4(1, 0, 0, 1); }", "ps_5_0");
        const std::filesystem::path vsPath = fixtureDirectory / "vertex.cso";
        const std::filesystem::path psPath = fixtureDirectory / "pixel.cso";
        Require(SUCCEEDED(D3DWriteBlobToFile(vs.Get(), vsPath.c_str(), TRUE)), "VS fixture write failed");
        Require(SUCCEEDED(D3DWriteBlobToFile(ps.Get(), psPath.c_str(), TRUE)), "PS fixture write failed");
        const std::string vsFile = vsPath.string();
        const std::string psFile = psPath.string();
        D3D11_INPUT_ELEMENT_DESC layout = {
            "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0 };
        D3D11_INPUT_ELEMENT_DESC invalidLayout = layout;
        invalidLayout.Format = DXGI_FORMAT_UNKNOWN;

        // Compare wrapper HRESULTs with the device's actual errors, including layout failure.
        ID3D11Device* device = Renderer::GetDevice();
        ComPtr<ID3D11VertexShader> vertexShader;
        ComPtr<ID3D11PixelShader> pixelShader;
        ComPtr<ID3D11InputLayout> inputLayout;
        const HRESULT vsError = device->CreateVertexShader(ps->GetBufferPointer(), ps->GetBufferSize(), nullptr, &vertexShader);
        const HRESULT psError = device->CreatePixelShader(vs->GetBufferPointer(), vs->GetBufferSize(), nullptr, &pixelShader);
        const HRESULT layoutError = device->CreateInputLayout(&invalidLayout, 1, vs->GetBufferPointer(), vs->GetBufferSize(), &inputLayout);
        Require(FAILED(vsError) && FAILED(psError) && FAILED(layoutError), "Invalid fixtures unexpectedly succeeded");

        auto exercise = [&]
        {
            ComPtr<ID3D11VertexShader> vertex;
            ComPtr<ID3D11PixelShader> pixel;
            ComPtr<ID3D11InputLayout> input;
            Require(SUCCEEDED(Renderer::CreateVertexShader(&vertex, &input, &layout, 1, vsFile.c_str())), "Valid VS failed");
            Require(SUCCEEDED(Renderer::CreatePixelShader(&pixel, psFile.c_str())), "Valid PS failed");
            vertex.Reset(); input.Reset(); pixel.Reset();
            Require(Renderer::CreateVertexShader(&vertex, &input, &layout, 1, psFile.c_str()) == vsError,
                "VS failure was not propagated");
            Require(Renderer::CreateVertexShader(&vertex, &input, &invalidLayout, 1, vsFile.c_str()) == layoutError,
                "Layout failure was not propagated");
            Require(!vertex && !input, "Layout failure retained a partial shader");
            Require(Renderer::CreatePixelShader(&pixel, vsFile.c_str()) == psError, "PS failure was not propagated");
        };
        for (int i = 0; i < 8; ++i) exercise(); // Warm up runtime allocations.
        _CrtMemState before{}, after{}, difference{};
        _CrtMemCheckpoint(&before);
        for (int i = 0; i < 32; ++i) exercise();
        _CrtMemCheckpoint(&after);
        _CrtMemDifference(&difference, &before, &after);
        Require(difference.lCounts[_NORMAL_BLOCK] == 0 && difference.lSizes[_NORMAL_BLOCK] == 0,
            "Repeated shader creation leaked CRT heap allocations");

        {
            Shader shader;
            Require(!shader.IsValid(), "New shader is valid");
            Require(SUCCEEDED(shader.Create(vsFile, psFile, InputElementType::Model)) && shader.IsValid(), "Shader initialization failed");
            Require(shader.Create(psFile, psFile, InputElementType::Model) == vsError && !shader.IsValid(), "Shader hid VS failure");
            Require(shader.Create(vsFile, vsFile, InputElementType::Model) == psError && !shader.IsValid(), "Shader hid PS failure");
            Require(SUCCEEDED(shader.Create(vsFile, psFile, InputElementType::Model)) && shader.IsValid(), "Shader retry failed");
        }

        // A failed Shader::Create must not mark PostProcess initialized; retry must work.
        const std::filesystem::path postVS = fixtureDirectory / "Shader/PostProcess/PostProcessVertexShader.cso";
        const std::filesystem::path postPS = fixtureDirectory / "Shader/PostProcess/PostProcessPixelShader.cso";
        Require(SUCCEEDED(D3DWriteBlobToFile(vs.Get(), postVS.c_str(), TRUE)), "Post VS write failed");
        Require(SUCCEEDED(D3DWriteBlobToFile(vs.Get(), postPS.c_str(), TRUE)), "Invalid post PS write failed");
        std::filesystem::current_path(fixtureDirectory);
        {
            PostProcess post;
            Require(!post.Init(), "PostProcess hid shader failure");
            Require(SUCCEEDED(D3DWriteBlobToFile(ps.Get(), postPS.c_str(), TRUE)), "Post PS repair failed");
            Require(post.Init(), "PostProcess retry failed");
        }
        std::filesystem::current_path(originalDirectory);
        Renderer::UninitDevice();
        std::cout << "PASS: shader creation, HRESULT propagation, partial cleanup, retry, CRT heap, PostProcess failure\n";
        return 0;
    }
    catch (const std::exception& error)
    {
        std::filesystem::current_path(originalDirectory);
        Renderer::UninitDevice();
        std::cerr << "FAIL: " << error.what() << '\n';
        return 1;
    }
}
