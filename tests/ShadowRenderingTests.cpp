#include "Renderer.h"
#include "Shadow/ShadowRenderer.h"
#include "Light/LightManager.h"
#include "LightComponent.h"
#include "GameObject.h"
#include "Mesh.h"
#include "TestSupport.h"
#include <d3dcompiler.h>
#include <d3d11shader.h>
#include <iostream>
#include <filesystem>
#include <memory>
#include <stdexcept>
#include <vector>

using namespace DirectX::SimpleMath;

/**
 * @brief 本番シェーダーを警告も失敗扱いとしてコンパイルする
 * @param file ソース
 * @param profile 対象ステージ
 * @return バイトコード
 */
static ComPtr<ID3DBlob> Compile(const wchar_t* file, const char* profile)
{
	ComPtr<ID3DBlob> code, errors;
	const HRESULT hr = D3DCompileFromFile(file, nullptr, D3D_COMPILE_STANDARD_FILE_INCLUDE, "main", profile,
		D3DCOMPILE_ENABLE_STRICTNESS | D3DCOMPILE_WARNINGS_ARE_ERRORS, 0, &code, &errors);
	if (FAILED(hr) && errors) std::cerr << static_cast<const char*>(errors->GetBufferPointer());
	Require(SUCCEEDED(hr), "Shader compilation failed");
	return code;
}

/** @brief 実際にコンパイルしたHLSLの定数配置をCPU構造体と照合する */
static void CheckShaderLayout()
{
	Microsoft::WRL::ComPtr<ID3DBlob> code = Compile(L"Shader/ModelPixelShader.hlsl", "ps_5_0");
	ComPtr<ID3D11ShaderReflection> reflection;
	Require(SUCCEEDED(D3DReflect(code->GetBufferPointer(), code->GetBufferSize(), __uuidof(ID3D11ShaderReflection),
		reinterpret_cast<void**>(reflection.GetAddressOf()))), "Reflection failed");
	D3D11_SHADER_BUFFER_DESC desc{};
	ID3D11ShaderReflectionConstantBuffer* lights = reflection->GetConstantBufferByName("LightBuffer");
	Require(SUCCEEDED(lights->GetDesc(&desc)) && desc.Size == sizeof(LightConstantBuffer), "LightBuffer size mismatch");
	D3D11_SHADER_VARIABLE_DESC variable{};
	lights->GetVariableByName("lightCount")->GetDesc(&variable);
	Require(variable.StartOffset == offsetof(LightConstantBuffer, lightCount), "Light count offset mismatch");
	D3D11_SHADER_TYPE_DESC member{};
	lights->GetVariableByName("lights")->GetType()->GetMemberTypeByName("shadowIndex")->GetDesc(&member);
	Require(member.Offset == offsetof(LightData, shadowIndex), "Shadow index offset mismatch");
	ID3D11ShaderReflectionConstantBuffer* shadows = reflection->GetConstantBufferByName("ShadowLightConstants");
	Require(SUCCEEDED(shadows->GetDesc(&desc)) && desc.Size == sizeof(ShadowSceneConstants), "Shadow constants size mismatch");
	shadows->GetVariableByName("pointDepthParams")->GetDesc(&variable);
	Require(variable.StartOffset == offsetof(ShadowSceneConstants, pointDepthParams), "Point parameters offset mismatch");
	shadows->GetVariableByName("shadowEnabled")->GetDesc(&variable);
	Require(variable.StartOffset == offsetof(ShadowSceneConstants, shadowEnabled), "Shadow enable offset mismatch");
}

/**
 * @brief 本番の比較関数でスポット10枚・キューブ60面の影と非遮蔽をGPU評価する
 * @param shadows 描画済みの影
 */
static void CheckSampling(ShadowRenderer& shadows)
{
	ID3D11Device* device = Renderer::GetDevice();
	ID3D11DeviceContext* context = Renderer::GetDeviceContext();
	// 標準インクルード処理が本番シェーダーの共通ファイルも解決できるよう、そのディレクトリを基準にする。
	const std::filesystem::path originalDirectory = std::filesystem::current_path();
	std::filesystem::current_path(originalDirectory / "Shader");
	Microsoft::WRL::ComPtr<ID3DBlob> code = Compile(L"../../tests/ShadowSamplingTest.hlsl", "cs_5_0");
	std::filesystem::current_path(originalDirectory);
	ComPtr<ID3D11ComputeShader> shader;
	Require(SUCCEEDED(device->CreateComputeShader(code->GetBufferPointer(), code->GetBufferSize(), nullptr, &shader)), "Compute shader failed");
	D3D11_BUFFER_DESC desc{};
	desc.ByteWidth = 70 * sizeof(Vector2);
	desc.Usage = D3D11_USAGE_DEFAULT;
	desc.BindFlags = D3D11_BIND_UNORDERED_ACCESS;
	desc.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
	desc.StructureByteStride = sizeof(Vector2);
	ComPtr<ID3D11Buffer> output, staging;
	Require(SUCCEEDED(device->CreateBuffer(&desc, nullptr, &output)), "Sampling output failed");
	ComPtr<ID3D11UnorderedAccessView> uav;
	Require(SUCCEEDED(device->CreateUnorderedAccessView(output.Get(), nullptr, &uav)), "Sampling UAV failed");
	desc.Usage = D3D11_USAGE_STAGING;
	desc.BindFlags = 0;
	desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
	desc.MiscFlags = 0;
	Require(SUCCEEDED(device->CreateBuffer(&desc, nullptr, &staging)), "Sampling staging failed");
	shadows.BindSceneResources();
	ID3D11ShaderResourceView* maps[2]{};
	context->PSGetShaderResources(1, 2, maps);
	ComPtr<ID3D11Buffer> constants;
	context->PSGetConstantBuffers(6, 1, constants.GetAddressOf());
	ID3D11Buffer* buffer = constants.Get();
	ID3D11SamplerState* sampler = shadows.GetShadowSampler();
	ID3D11UnorderedAccessView* target = uav.Get();
	context->CSSetShader(shader.Get(), nullptr, 0);
	context->CSSetShaderResources(1, 2, maps);
	context->CSSetConstantBuffers(6, 1, &buffer);
	context->CSSetSamplers(1, 1, &sampler);
	context->CSSetUnorderedAccessViews(0, 1, &target, nullptr);
	context->Dispatch(1, 1, 1);
	// 次のShadow Passが同じ配列へ書き込めるよう、テスト専用のCS参照も解除する。
	ID3D11ShaderResourceView* nullMaps[2]{};
	context->CSSetShaderResources(1, 2, nullMaps);
	target = nullptr;
	context->CSSetUnorderedAccessViews(0, 1, &target, nullptr);
	context->CSSetShader(nullptr, nullptr, 0);
	for (ID3D11ShaderResourceView* map : maps) map->Release();
	context->CopyResource(staging.Get(), output.Get());
	D3D11_MAPPED_SUBRESOURCE mapped{};
	Require(SUCCEEDED(context->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped)), "Sampling readback failed");
	const Vector2* values = static_cast<const Vector2*>(mapped.pData);
	bool correct = true;
	for (int i = 0; i < 70; ++i)
	{
		if (!(values[i].x <= 0.01f && values[i].y >= 0.99f))
		{
			std::cerr << "Incorrect shadow sample " << i << ": " << values[i].x << ", " << values[i].y << '\n';
			correct = false;
		}
	}
	context->Unmap(staging.Get(), 0);
	Require(correct, "Shadow visibility mismatch");
}

/**
 * @brief 実際のGPUで70Pass、配列バインド、カリング、深度比較、空フレームを検証する
 * @return 成功時0
 */
int main()
{
	try
	{
		CheckShaderLayout();
		Require(SUCCEEDED(Renderer::InitDevice()), "Device initialization failed");
		ShadowRenderer& shadows = *Renderer::GetShadowRenderer();
		std::vector<std::unique_ptr<GameObject>> owners;
		for (int i = 0; i < 20; ++i)
		{
			auto owner = std::make_unique<GameObject>();
			owner->AddComponent<LightComponent>()->LoadComponent({{"LightType", i % 2}, {"Range", 23.5f}});
			owners.push_back(std::move(owner));
		}
		ShadowFrameData frame;
		LightManager::GetInstance().BuildLightBuffer(&frame);
		Require(frame.spotCount == 10 && frame.pointCount == 10, "Fixture lights missing");
		shadows.BeginFrame(frame);
		ID3D11Device* device = Renderer::GetDevice();
		ID3D11DeviceContext* context = Renderer::GetDeviceContext();
		// 閉じた箱なら表面カリング中も裏面に深度が残るため、実際のバイアス設定で比較できる。
		const Vector3 vertices[] = {{-0.5f,-0.5f,-0.5f}, {0.5f,-0.5f,-0.5f}, {0.5f,0.5f,-0.5f}, {-0.5f,0.5f,-0.5f},
			{-0.5f,-0.5f,0.5f}, {0.5f,-0.5f,0.5f}, {0.5f,0.5f,0.5f}, {-0.5f,0.5f,0.5f}};
		const UINT indices[] = {0,2,1,0,3,2, 4,5,6,4,6,7, 0,1,5,0,5,4, 3,7,6,3,6,2, 0,4,7,0,7,3, 1,2,6,1,6,5};
		D3D11_BUFFER_DESC desc{};
		desc.Usage = D3D11_USAGE_IMMUTABLE;
		desc.ByteWidth = sizeof(vertices);
		desc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
		D3D11_SUBRESOURCE_DATA data{};
		data.pSysMem = vertices;
		ComPtr<ID3D11Buffer> vertexBuffer, indexBuffer;
		Require(SUCCEEDED(device->CreateBuffer(&desc, &data, &vertexBuffer)), "Vertex buffer failed");
		desc.ByteWidth = sizeof(indices);
		desc.BindFlags = D3D11_BIND_INDEX_BUFFER;
		data.pSysMem = indices;
		Require(SUCCEEDED(device->CreateBuffer(&desc, &data, &indexBuffer)), "Index buffer failed");
		ID3D11Buffer* vb = vertexBuffer.Get();
		const UINT stride = sizeof(Vector3), offset = 0;
		context->IASetVertexBuffers(0, 1, &vb, &stride, &offset);
		context->IASetIndexBuffer(indexBuffer.Get(), DXGI_FORMAT_R32_UINT, 0);
		std::vector<Subset> subsets(1);
		subsets[0].indexNum = 36;
		const Vector3 positions[] = {{5,0,0}, {-5,0,0}, {0,5,0}, {0,-5,0}, {0,0,5}, {0,0,-5}};
		/** @brief 六方向の箱を現在の影Passでカリングし、可視な箱だけ描画する */
		auto draw = [&]
		{
			for (const Vector3& position : positions)
			{
				if (shadows.IsVisibleInPass(DirectX::BoundingBox(position, Vector3(0.5f))))
					shadows.DrawMesh(Matrix::CreateTranslation(position), subsets);
				else
					shadows.RecordCulledDraws(1);
			}
			shadows.EndPass();
		};
		for (int i = 0; i < 10; ++i)
		{
			Require(shadows.BeginSpotPass(i, frame.spots[i]), "Spot pass failed");
			draw();
			for (int face = 0; face < 6; ++face)
			{
				Require(shadows.BeginPointFacePass(i, face, frame.points[i].faces[face]), "Point face failed");
				draw();
			}
		}
		Require(shadows.GetPassCount() == 70 && shadows.GetDrawCount() == 70 && shadows.GetCulledDrawCount() == 350,
			"Pass or culling counters incorrect");
		CheckSampling(shadows);
		Require(shadows.SetResolution(256) && !shadows.SetResolution(123), "Resolution validation failed");
		shadows.BeginFrame({});
		Require(shadows.GetPassCount() == 0 && !shadows.BeginSpotPass(0, frame.spots[0]), "Empty frame retained shadows");
		shadows.BindSceneResources();
		ComPtr<ID3D11ShaderResourceView> spot;
		context->PSGetShaderResources(1, 1, spot.GetAddressOf());
		ComPtr<ID3D11Resource> resource;
		spot->GetResource(&resource);
		ComPtr<ID3D11Texture2D> texture;
		Require(SUCCEEDED(resource.As(&texture)), "Spot texture query failed");
		D3D11_TEXTURE2D_DESC textureDesc{};
		texture->GetDesc(&textureDesc);
		Require(textureDesc.Width == 256 && textureDesc.ArraySize == 10, "Deferred resize failed");
		owners.clear();
		Renderer::UninitDevice();
		std::cout << "ShadowRenderingTests PASS: 70 passes, draws before/after culling = 420/70; all 70 shadow comparisons correct\n";
		return 0;
	}
	catch (const std::exception& error)
	{
		std::cerr << error.what() << '\n';
		Renderer::UninitDevice();
		return 1;
	}
}
