#include "../DirectXFrameworkVer2/Source/System/Render/Renderer.h"
#include "../DirectXFrameworkVer2/Source/System/Mesh/Model/Mesh.h"
#include "../DirectXFrameworkVer2/Source/System/Mesh/OutlineGeometry.h"
#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>
#include <wrl/client.h>
#include <iostream>
#include <stdexcept>
#include <limits>
#include <cstring>

using Microsoft::WRL::ComPtr;
using namespace DirectX::SimpleMath;

static void Require(bool condition, const char* message)
{
    if (!condition) throw std::runtime_error(message);
}

static void CheckOutlineNormals()
{
    // 三角形の重複数が偏っていても、角の法線が一つの面へ引っ張られないことを確認する。
    std::vector<Vertex3D> corner(10);
    for (Vertex3D& vertex : corner) vertex.normal = Vector3::UnitX;
    corner.back().normal = Vector3::UnitY;
    corner.push_back({ Vector3(0, 0, .00001f), -Vector3::UnitZ, Color(1,1,1,1), Vector2::Zero });
    const std::vector<Vertex3D> smoothed = OutlineGeometry::BuildVertices(corner);
    Vector3 expected(1,1,0);
    expected.Normalize();
    Require((smoothed[0].normal - expected).LengthSquared() < 1.0e-8f, "Duplicated triangles biased normals");
    Require(smoothed.back().normal == -Vector3::UnitZ, "Nearby thin surface was incorrectly welded");
    Require(corner[0].normal == Vector3::UnitX, "Lighting normal was modified");
    std::vector<Vertex3D> opposing(2);
    opposing[0].normal = Vector3::UnitX;
    opposing[1].normal = -Vector3::UnitX;
    for (const Vertex3D& vertex : OutlineGeometry::BuildVertices(opposing))
        Require(vertex.normal == Vector3::Zero, "Opposing normals produced invalid extrusion");
    Require(OutlineGeometry::BuildVertices({}).empty(), "Empty geometry failed");

    // StaticMesh と同じ設定で、面ごとに法線が分かれたスイッチと板を読み込む。
    for (const char* file : { "assets/Mesh/WallPowerSwitch/GEO_WallSwitchButton.fbx", "assets/Mesh/DoorBarricadePlank/GEO_DoorBarricadePlank.fbx" })
    {
        Assimp::Importer importer;
        const aiScene* scene = importer.ReadFile(file,
            aiProcess_ConvertToLeftHanded | aiProcess_Triangulate | aiProcess_PreTransformVertices);
        Require(scene != nullptr, "Mesh import failed");
        std::vector<Vertex3D> source;
        for (unsigned m = 0; m < scene->mNumMeshes; ++m)
        {
            const aiMesh* mesh = scene->mMeshes[m];
            Require(mesh->HasNormals(), "Mesh has no normals");
            for (unsigned v = 0; v < mesh->mNumVertices; ++v)
            {
                const aiVector3D& p = mesh->mVertices[v];
                const aiVector3D& n = mesh->mNormals[v];
                Vertex3D vertex{};
                vertex.position = Vector3(p.x, p.y, p.z);
                vertex.normal = Vector3(n.x, n.y, n.z);
                vertex.color = Color(1,1,1,1);
                if (mesh->HasTextureCoords(0)) vertex.uv = Vector2(mesh->mTextureCoords[0][v].x, mesh->mTextureCoords[0][v].y);
                source.push_back(vertex);
            }
        }
        const std::vector<Vertex3D> original = source;
        const std::vector<Vertex3D> outline = OutlineGeometry::BuildVertices(source);
        Require(outline.size() == source.size(), "Vertex/subset offsets changed");
        Require(memcmp(original.data(), source.data(), source.size() * sizeof(Vertex3D)) == 0, "Source mesh changed");
        std::map<std::array<float, 3>, Vector3> directions;
        size_t changed = 0;
        for (size_t i = 0; i < outline.size(); ++i)
        {
            const Vertex3D& result = outline[i];
            Require(result.position == source[i].position && result.uv == source[i].uv && result.color == source[i].color,
                "Outline changed geometry, UV, or color");
            Require(std::abs(result.normal.LengthSquared() - 1.0f) < 1.0e-5f, "Invalid mesh outline normal");
            const std::array<float, 3> key{ result.position.x, result.position.y, result.position.z };
            const auto [entry, inserted] = directions.emplace(key, result.normal);
            Require(inserted || entry->second == result.normal, "Mesh corner still separates during extrusion");
            if ((result.normal - source[i].normal).LengthSquared() > 1.0e-6f) ++changed;
        }
        Require(changed > 0, "Test asset did not exercise split normals");
        std::cout << "PASS: " << file << ": " << changed << " normals smoothed; shared corners agree; source unchanged\n";
    }
}

// DirectXFrameworkVer2 を作業ディレクトリにして実行する（通常のシェーダー探索パスを使用）。
int main()
{
    try
    {
        CheckOutlineNormals();
        Require(SUCCEEDED(Renderer::InitDevice()), "Device/outline initialization failed");
        {
            Renderer renderer;
            ID3D11Device* device = Renderer::GetDevice();
            ID3D11DeviceContext* context = Renderer::GetDeviceContext();
            constexpr UINT Size = 128;
            D3D11_TEXTURE2D_DESC textureDesc{};
            textureDesc.Width = textureDesc.Height = Size;
            textureDesc.MipLevels = textureDesc.ArraySize = 1;
            textureDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
            textureDesc.SampleDesc.Count = 1;
            textureDesc.BindFlags = D3D11_BIND_RENDER_TARGET;
            ComPtr<ID3D11Texture2D> target;
            ComPtr<ID3D11RenderTargetView> rtv;
            Require(SUCCEEDED(device->CreateTexture2D(&textureDesc, nullptr, &target)), "Target failed");
            Require(SUCCEEDED(device->CreateRenderTargetView(target.Get(), nullptr, &rtv)), "RTV failed");
            textureDesc.Format = DXGI_FORMAT_D32_FLOAT;
            textureDesc.BindFlags = D3D11_BIND_DEPTH_STENCIL;
            ComPtr<ID3D11Texture2D> depth;
            ComPtr<ID3D11DepthStencilView> dsv;
            Require(SUCCEEDED(device->CreateTexture2D(&textureDesc, nullptr, &depth)), "Depth failed");
            Require(SUCCEEDED(device->CreateDepthStencilView(depth.Get(), nullptr, &dsv)), "DSV failed");
            context->OMSetRenderTargets(1, rtv.GetAddressOf(), dsv.Get());
            D3D11_VIEWPORT viewport{ 0, 0, float(Size), float(Size), 0, 1 };
            context->RSSetViewports(1, &viewport);

            // 輪郭線の隙間を再現するため、面ごとに異なる法線を持つ箱の角を作る。
            std::vector<Vertex3D> corners;
            for (int z = 0; z < 2; ++z)
                for (int y = 0; y < 2; ++y)
                    for (int x = 0; x < 2; ++x)
                    {
                        Vector3 normal(float(x * 2 - 1), float(y * 2 - 1), float(z * 2 - 1));
                        normal.Normalize();
                        corners.push_back({ Vector3(x ? .4f : -.4f, y ? .4f : -.4f, z ? .7f : .3f),
                            normal, Color(0, 0, 1, 1), Vector2::Zero });
                    }
            // D3D のビューポートで正面になる巻き順を使用し、サブセットの非ゼロ開始位置も確認する。
            const unsigned cornerIndices[] = { 0,2,1, 1,2,3, 4,5,6, 5,7,6,
                0,4,2, 4,6,2, 1,3,5, 5,3,7, 0,1,4, 1,5,4, 2,6,3, 3,6,7 };
            const Vector3 faceNormals[] = { -Vector3::UnitZ, Vector3::UnitZ, -Vector3::UnitX,
                Vector3::UnitX, -Vector3::UnitY, Vector3::UnitY };
            std::vector<Vertex3D> vertices;
            std::vector<unsigned> indices;
            for (unsigned i = 0; i < std::size(cornerIndices); ++i)
            {
                Vertex3D vertex = corners[cornerIndices[i]];
                vertex.normal = faceNormals[i / 6];
                vertices.push_back(vertex);
                indices.push_back(i);
            }
            std::vector<Vertex3D> outlineVertices = OutlineGeometry::BuildVertices(vertices);
            ComPtr<ID3D11Buffer> vb, outlineVB, ib;
            Require(Renderer::CreateVertexBufferWrite(sizeof(Vertex3D), UINT(vertices.size()), vertices.data(), &vb), "VB failed");
            Require(Renderer::CreateVertexBufferWrite(sizeof(Vertex3D), UINT(outlineVertices.size()), outlineVertices.data(), &outlineVB), "Outline VB failed");
            Require(Renderer::CreateIndexBuffer(sizeof(unsigned), UINT(std::size(indices)),
                indices.data(), &ib), "IB failed");
            UINT stride = sizeof(Vertex3D), offset = 0;
            context->IASetVertexBuffers(0, 1, vb.GetAddressOf(), &stride, &offset);
            context->IASetIndexBuffer(ib.Get(), DXGI_FORMAT_R32_UINT, 0);
            context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
            std::vector<Subset> subsets(2);
            subsets[0].indexNum = 6;
            subsets[1].indexBase = 6;
            subsets[1].indexNum = UINT(std::size(indices)) - 6;

            ComPtr<ID3D11Buffer> matrixBuffer;
            Require(Renderer::CreateConstantBuffer(sizeof(Matrix), &matrixBuffer), "Matrix buffer failed");
            const Matrix identity = Matrix::Identity;
            context->UpdateSubresource(matrixBuffer.Get(), 0, nullptr, &identity, 0, 0);
            for (UINT slot = 0; slot < 3; ++slot)
                context->VSSetConstantBuffers(slot, 1, matrixBuffer.GetAddressOf());
            // 既に使用中の b5 スロットも含め、輪郭描画後に元の状態へ戻ることを確認する。
            context->VSSetConstantBuffers(5, 1, matrixBuffer.GetAddressOf());
            context->PSSetConstantBuffers(5, 1, matrixBuffer.GetAddressOf());

            const char* source =
                "float4 VS(float3 p:POSITION):SV_POSITION{return float4(p,1);}"
                "float4 PS():SV_TARGET{return float4(0,0,1,1);}";
            ComPtr<ID3DBlob> vsCode, psCode;
            Require(SUCCEEDED(D3DCompile(source, strlen(source), nullptr, nullptr, nullptr, "VS", "vs_5_0", 0, 0, &vsCode, nullptr)), "VS failed");
            Require(SUCCEEDED(D3DCompile(source, strlen(source), nullptr, nullptr, nullptr, "PS", "ps_5_0", 0, 0, &psCode, nullptr)), "PS failed");
            ComPtr<ID3D11VertexShader> vs;
            ComPtr<ID3D11PixelShader> ps;
            ComPtr<ID3D11InputLayout> layout;
            Require(SUCCEEDED(device->CreateVertexShader(vsCode->GetBufferPointer(), vsCode->GetBufferSize(), nullptr, &vs)), "VS creation failed");
            Require(SUCCEEDED(device->CreatePixelShader(psCode->GetBufferPointer(), psCode->GetBufferSize(), nullptr, &ps)), "PS creation failed");
            D3D11_INPUT_ELEMENT_DESC element{ "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0 };
            Require(SUCCEEDED(device->CreateInputLayout(&element, 1, vsCode->GetBufferPointer(), vsCode->GetBufferSize(), &layout)), "Layout failed");
            context->VSSetShader(vs.Get(), nullptr, 0);
            context->PSSetShader(ps.Get(), nullptr, 0);
            context->IASetInputLayout(layout.Get());
            Renderer::SetDepthState(DepthState::ReadWrite);
            Renderer::SetBlendState(BlendState::None);

            auto readPixels = [&]()
            {
                D3D11_TEXTURE2D_DESC desc{};
                target->GetDesc(&desc);
                desc.Usage = D3D11_USAGE_STAGING;
                desc.BindFlags = 0;
                desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
                ComPtr<ID3D11Texture2D> staging;
                Require(SUCCEEDED(device->CreateTexture2D(&desc, nullptr, &staging)), "Staging failed");
                context->CopyResource(staging.Get(), target.Get());
                D3D11_MAPPED_SUBRESOURCE mapped{};
                Require(SUCCEEDED(context->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped)), "Readback failed");
                std::vector<unsigned> pixels(Size * Size);
                for (UINT y = 0; y < Size; ++y)
                    memcpy(pixels.data() + y * Size, static_cast<const char*>(mapped.pData) + y * mapped.RowPitch, Size * 4);
                context->Unmap(staging.Get(), 0);
                return pixels;
            };
            auto clear = [&](float depthValue = 1.0f)
            {
                const float black[4] = { 0,0,0,1 };
                context->ClearRenderTargetView(rtv.Get(), black);
                context->ClearDepthStencilView(dsv.Get(), D3D11_CLEAR_DEPTH, depthValue, 0);
            };
            auto drawNormal = [&]()
            {
                Renderer::SetDepthState(DepthState::ReadWrite);
                Renderer::SetBlendState(BlendState::None);
                context->DrawIndexed(UINT(std::size(indices)), 0, 0);
            };
            const Color red(1,0,0,1), green(0,1,0,1);
            auto drawOutline = [&](float width, const Color& color)
            {
                context->IASetVertexBuffers(0, 1, outlineVB.GetAddressOf(), &stride, &offset);
                renderer.DrawMeshOutline(subsets, width, color);
                context->IASetVertexBuffers(0, 1, vb.GetAddressOf(), &stride, &offset);
            };
            clear();
            drawNormal();
            const std::vector<unsigned int> baseline = readPixels();
            Require(baseline[Size / 2 * Size + Size / 2] == 0xffff0000u, "Normal cube not visible");
            // 面ごとの法線をそのまま使う旧方式では、この正面向きの箱に輪郭が出ないことを確認する。
            renderer.DrawMeshOutline(subsets, .10f, red);
            Require(readPixels() == baseline, "Hard-edge regression fixture did not reproduce the missing outline");

            ComPtr<ID3D11RasterizerState> savedRasterizer;
            ComPtr<ID3D11DepthStencilState> savedDepth;
            ComPtr<ID3D11BlendState> savedBlend;
            Renderer::SetDepthState(DepthState::ReadOnly);
            UINT savedRef, savedMask;
            FLOAT savedFactor[4];
            context->RSGetState(&savedRasterizer);
            context->OMGetDepthStencilState(&savedDepth, &savedRef);
            context->OMGetBlendState(&savedBlend, savedFactor, &savedMask);
            drawOutline(.10f, red);
            const std::vector<unsigned int> thin = readPixels();
            size_t thinCount = 0;
            for (size_t i = 0; i < thin.size(); ++i)
            {
                if (baseline[i] == 0xffff0000u) Require(thin[i] == baseline[i], "Outline changed model interior");
                if (thin[i] == 0xff0000ffu) ++thinCount;
            }
            Require(thinCount > 0, "Missing outline pixels");
            ComPtr<ID3D11RasterizerState> actualRasterizer;
            ComPtr<ID3D11DepthStencilState> actualDepth;
            ComPtr<ID3D11BlendState> actualBlend;
            ComPtr<ID3D11VertexShader> actualVS;
            ComPtr<ID3D11PixelShader> actualPS;
            ComPtr<ID3D11InputLayout> actualLayout;
            ComPtr<ID3D11Buffer> actualVC, actualPC;
            UINT actualRef, actualMask;
            FLOAT actualFactor[4];
            context->RSGetState(&actualRasterizer);
            context->OMGetDepthStencilState(&actualDepth, &actualRef);
            context->OMGetBlendState(&actualBlend, actualFactor, &actualMask);
            context->VSGetShader(&actualVS, nullptr, nullptr);
            context->PSGetShader(&actualPS, nullptr, nullptr);
            context->IAGetInputLayout(&actualLayout);
            context->VSGetConstantBuffers(5, 1, &actualVC);
            context->PSGetConstantBuffers(5, 1, &actualPC);
            Require(actualRasterizer == savedRasterizer && actualDepth == savedDepth && actualBlend == savedBlend &&
                actualRef == savedRef && actualMask == savedMask && memcmp(actualFactor, savedFactor, sizeof(savedFactor)) == 0 &&
                actualVS == vs && actualPS == ps && actualLayout == layout && actualVC == matrixBuffer && actualPC == matrixBuffer,
                "Outline leaked GPU state");

            // 後から描く奥のモデルは輪郭を消さず、手前のモデルは輪郭を隠すことを確認する。
            auto uploadVertices = [&](const std::vector<Vertex3D>& data)
            {
                D3D11_MAPPED_SUBRESOURCE mapped{};
                Require(SUCCEEDED(context->Map(vb.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped)), "VB update failed");
                memcpy(mapped.pData, data.data(), data.size() * sizeof(Vertex3D));
                context->Unmap(vb.Get(), 0);
            };
            std::vector<Vertex3D> coveringVertices = vertices;
            for (Vertex3D& vertex : coveringVertices)
            {
                vertex.position.x *= 3;
                vertex.position.y *= 3;
                vertex.position.z = .95f;
            }
            uploadVertices(coveringVertices);
            drawNormal();
            const std::vector<unsigned int> behind = readPixels();
            for (size_t i = 0; i < thin.size(); ++i)
                if (thin[i] == 0xff0000ffu) Require(behind[i] == thin[i], "Later background erased outline");
            for (Vertex3D& vertex : coveringVertices) vertex.position.z = .05f;
            uploadVertices(coveringVertices);
            drawNormal();
            for (unsigned int pixel : readPixels()) Require(pixel == 0xffff0000u, "Later foreground did not hide outline");
            uploadVertices(vertices);

            clear(); drawNormal();
            drawOutline(.20f, green);
            const std::vector<unsigned int> thick = readPixels();
            size_t thickCount = 0;
            for (unsigned int pixel : thick) if (pixel == 0xff00ff00u) ++thickCount;
            Require(thickCount > thinCount, "Width/color change failed");
            clear(); drawNormal();
            drawOutline(0.0f, red);
            drawOutline(-1.0f, red);
            drawOutline(std::numeric_limits<float>::quiet_NaN(), red);
            drawOutline(.1f, Color(1,0,0,0));
            Require(readPixels() == baseline, "Zero/invalid width or transparent outline changed pixels");
            clear(.1f);
            const std::vector<unsigned int> occluded = readPixels();
            drawOutline(.1f, red);
            Require(readPixels() == occluded, "Outline visible through foreground depth");

            // この深度では拡大モデルの正面が通過し得るため、背面だけが隠れることを確認する。
            clear(.5f);
            const std::vector<unsigned int> culled = readPixels();
            drawOutline(.1f, red);
            Require(readPixels() == culled, "Front faces were not culled");
            std::cout << "PASS: outline pixels, width/color, interior, occlusion, draw order, front culling, state restoration\n";
        }
        Renderer::UninitDevice();
        return 0;
    }
    catch (const std::exception& error)
    {
        std::cerr << "FAIL: " << error.what() << '\n';
        Renderer::UninitDevice();
        return 1;
    }
}
