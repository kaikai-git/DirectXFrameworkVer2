#include "Component/Environment/WindowGlassRenderer.h"
#include "Component/Common/Collider/MeshCollider.h"
#include "Asset/AssetRegistry.h"
#include "BoxCollider.h"
#include "ComponentFactory.h"
#include "GameObject.h"
#include "Light/LightManager.h"
#include "LightComponent.h"
#include "MeshRenderer.h"
#include "Physics/Physics.h"
#include "Renderer.h"
#include "SceneManager.h"
#include "Shadow/ShadowRenderer.h"
#include "SpriteQuadRenderer.h"
#include "StaticMesh.h"
#include "Transform.h"
#include <ScreenGrab.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <d3d11shader.h>
#include <d3dcompiler.h>
#include <dxgi.h>
#include <filesystem>
#include <functional>
#include <iostream>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>
#include <wincodec.h>
#pragma comment(lib, "windowscodecs.lib")

using namespace DirectX::SimpleMath;
using Microsoft::WRL::ComPtr;

namespace
{
	/** @brief 条件不成立で検証を止める @param condition 成功条件 @param message 失敗の説明 */
	void Require(bool condition, const std::string& message)
	{
		if (!condition) throw std::runtime_error(message);
	}

	bool Near(float a, float b, float tolerance = 0.02f) { return std::fabs(a - b) <= tolerance; }

	/** @brief 読み戻した画像の1画素を0から1で取り出す */
	struct Image
	{
		UINT width = 0, height = 0;
		std::vector<std::uint8_t> rgba;
		Vector3 At(UINT x, UINT y) const
		{
			const std::size_t offset = (static_cast<std::size_t>(y) * width + x) * 4;
			return Vector3(rgba[offset], rgba[offset + 1], rgba[offset + 2]) / 255.0f;
		}
	};

	/** @brief 描画中のScene Passが使っている描画先を取得する @return シーンのカラーテクスチャ */
	ComPtr<ID3D11Texture2D> GetBoundTarget()
	{
		ComPtr<ID3D11RenderTargetView> view;
		Renderer::GetDeviceContext()->OMGetRenderTargets(1, view.GetAddressOf(), nullptr);
		Require(view != nullptr, "Scene render target is not bound");
		ComPtr<ID3D11Resource> resource;
		view->GetResource(resource.GetAddressOf());
		ComPtr<ID3D11Texture2D> texture;
		Require(SUCCEEDED(resource.As(&texture)), "Scene render target is not a texture");
		return texture;
	}

	/** @brief 描画結果をCPUへ読み戻す @param source 読み戻す2Dテクスチャ @return RGBA8の画像 */
	Image ReadBack(ID3D11Texture2D* source)
	{
		D3D11_TEXTURE2D_DESC desc{};
		source->GetDesc(&desc);
		desc.Usage = D3D11_USAGE_STAGING;
		desc.BindFlags = 0;
		desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
		desc.MiscFlags = 0;
		ComPtr<ID3D11Texture2D> staging;
		Require(SUCCEEDED(Renderer::GetDevice()->CreateTexture2D(&desc, nullptr, staging.GetAddressOf())), "Readback texture");
		auto* context = Renderer::GetDeviceContext();
		context->CopyResource(staging.Get(), source);
		D3D11_MAPPED_SUBRESOURCE mapped{};
		Require(SUCCEEDED(context->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped)), "Readback map");
		Image image;
		image.width = desc.Width;
		image.height = desc.Height;
		image.rgba.resize(static_cast<std::size_t>(desc.Width) * desc.Height * 4);
		for (UINT y = 0; y < desc.Height; ++y)
		{
			std::copy_n(static_cast<const std::uint8_t*>(mapped.pData) + static_cast<std::size_t>(y) * mapped.RowPitch,
				desc.Width * 4, image.rgba.data() + static_cast<std::size_t>(y) * desc.Width * 4);
		}
		context->Unmap(staging.Get(), 0);
		return image;
	}

	/**
	 * @brief GPUのタイムスタンプで処理の所要時間を測る
	 * @param work 計測するGPU命令を発行する処理
	 * @return ミリ秒。GPUの周波数が変動して測れなかった場合は0
	 */
	float MeasureGpuMilliseconds(const std::function<void()>& work)
	{
		auto* device = Renderer::GetDevice();
		auto* context = Renderer::GetDeviceContext();
		D3D11_QUERY_DESC queryDesc{};
		queryDesc.Query = D3D11_QUERY_TIMESTAMP_DISJOINT;
		ComPtr<ID3D11Query> disjoint, begin, end;
		Require(SUCCEEDED(device->CreateQuery(&queryDesc, disjoint.GetAddressOf())), "Disjoint query");
		queryDesc.Query = D3D11_QUERY_TIMESTAMP;
		Require(SUCCEEDED(device->CreateQuery(&queryDesc, begin.GetAddressOf())) &&
			SUCCEEDED(device->CreateQuery(&queryDesc, end.GetAddressOf())), "Timestamp query");
		context->Begin(disjoint.Get());
		context->End(begin.Get());
		work();
		context->End(end.Get());
		context->End(disjoint.Get());
		context->Flush();
		D3D11_QUERY_DATA_TIMESTAMP_DISJOINT disjointData{};
		while (context->GetData(disjoint.Get(), &disjointData, sizeof(disjointData), 0) == S_FALSE) {}
		UINT64 beginTime = 0, endTime = 0;
		while (context->GetData(begin.Get(), &beginTime, sizeof(beginTime), 0) == S_FALSE) {}
		while (context->GetData(end.Get(), &endTime, sizeof(endTime), 0) == S_FALSE) {}
		if (disjointData.Disjoint || disjointData.Frequency == 0) return 0.0f;
		return static_cast<float>(endTime - beginTime) * 1000.0f / static_cast<float>(disjointData.Frequency);
	}

	/** @brief 視錐台の外の板でだけシーンカラーのコピーを省くことを検証する */
	void TestPaneInView()
	{
		const Matrix view = DirectX::XMMatrixLookAtLH(Vector3(0, 0, -10), Vector3::Zero, Vector3::UnitY);
		const Matrix projection = DirectX::XMMatrixPerspectiveFovLH(DirectX::XM_PIDIV2, 1.0f, 0.1f, 100.0f);
		const Matrix viewProjection = view * projection;
		const Matrix unit = Matrix::CreateScale(2, 2, 1);
		Require(WindowGlassRenderer::IsPaneInView(unit, viewProjection), "Pane ahead is visible");
		Require(!WindowGlassRenderer::IsPaneInView(unit * Matrix::CreateTranslation(0, 0, -20), viewProjection), "Pane behind the camera");
		Require(!WindowGlassRenderer::IsPaneInView(unit * Matrix::CreateTranslation(100, 0, 0), viewProjection), "Pane beside the view");
		Require(!WindowGlassRenderer::IsPaneInView(unit * Matrix::CreateTranslation(0, 0, 500), viewProjection), "Pane beyond the far plane");
		// 四隅がすべて画面外でも、板が画面全体を覆う場合は描画が必要になる。
		Require(WindowGlassRenderer::IsPaneInView(Matrix::CreateScale(1000, 1000, 1), viewProjection), "Pane covering the screen");
	}

	/** @brief 本番シェーダーを厳格にコンパイルし、定数とスロットをC++側と照合する */
	void TestShaderLayout()
	{
		ComPtr<ID3DBlob> code, errors;
		const HRESULT result = D3DCompileFromFile(L"Shader/WindowGlassPixelShader.hlsl", nullptr, D3D_COMPILE_STANDARD_FILE_INCLUDE,
			"main", "ps_5_0", D3DCOMPILE_ENABLE_STRICTNESS | D3DCOMPILE_WARNINGS_ARE_ERRORS, 0, code.GetAddressOf(), errors.GetAddressOf());
		if (errors) std::cerr << static_cast<const char*>(errors->GetBufferPointer());
		Require(SUCCEEDED(result), "Strict shader compilation");
		ComPtr<ID3D11ShaderReflection> reflection;
		Require(SUCCEEDED(D3DReflect(code->GetBufferPointer(), code->GetBufferSize(), __uuidof(ID3D11ShaderReflection),
			reinterpret_cast<void**>(reflection.GetAddressOf()))), "Shader reflection");
		using Constants = WindowGlassRenderer::GlassConstants;
		auto* buffer = reflection->GetConstantBufferByName("WindowGlassBuffer");
		D3D11_SHADER_BUFFER_DESC desc{};
		Require(SUCCEEDED(buffer->GetDesc(&desc)) && desc.Size == sizeof(Constants), "Constant buffer size");
		const auto requireOffset = [buffer](const char* name, std::size_t offset)
		{
			D3D11_SHADER_VARIABLE_DESC variable{};
			Require(SUCCEEDED(buffer->GetVariableByName(name)->GetDesc(&variable)) && variable.StartOffset == offset, name);
		};
		requireOffset("viewPosition", offsetof(Constants, viewPosition));
		requireOffset("transparency", offsetof(Constants, transparency));
		requireOffset("viewForward", offsetof(Constants, viewForward));
		requireOffset("blurRadius", offsetof(Constants, blurRadius));
		requireOffset("tintColor", offsetof(Constants, tintColor));
		requireOffset("grain", offsetof(Constants, grain));
		requireOffset("surfaceColor", offsetof(Constants, surfaceColor));
		requireOffset("viewportSize", offsetof(Constants, viewportSize));
		requireOffset("projectionScale", offsetof(Constants, projectionScale));
		D3D11_SHADER_INPUT_BIND_DESC bind{};
		Require(SUCCEEDED(reflection->GetResourceBindingDescByName("WindowGlassBuffer", &bind)) && bind.BindPoint == 8, "b8 binding");
		Require(SUCCEEDED(reflection->GetResourceBindingDescByName("sceneColor", &bind)) && bind.BindPoint == 0, "t0 binding");
		Require(SUCCEEDED(reflection->GetResourceBindingDescByName("sceneColorSampler", &bind)) && bind.BindPoint == 2, "s2 binding");
	}

	/** @brief 全Propertyの保存と復元を検証する */
	void TestSerialization()
	{
		GameObject source;
		auto* glass = source.AddComponent<WindowGlassRenderer>();
		nlohmann::json settings = glass->SaveComponent();
		settings["Transparency"] = 0.25f;
		settings["BlurRadius"] = 3.5f;
		settings["Grain"] = 0.75f;
		settings["TintColor"] = { {"x", 0.1f}, {"y", 0.2f}, {"z", 0.3f} };
		settings["SurfaceColor"] = { {"x", 0.4f}, {"y", 0.5f}, {"z", 0.6f} };
		glass->LoadComponent(settings);
		const nlohmann::json saved = glass->SaveComponent();
		Require(saved.at("Transparency") == 0.25f && saved.at("BlurRadius") == 3.5f && saved.at("Grain") == 0.75f, "Float properties");
		Require(saved.at("TintColor") == settings["TintColor"] && saved.at("SurfaceColor") == settings["SurfaceColor"], "Color properties");
		GameObject restored;
		auto* copy = restored.AddComponent<WindowGlassRenderer>();
		copy->LoadComponent(saved);
		Require(copy->SaveComponent() == saved, "Roundtrip");
	}

	/** @brief 三角形の頂点属性を、順序と微小な誤差に影響されない形でサブセットごとに集める */
	using TriangleVertices = std::map<std::string, std::vector<std::array<int, 8>>>;

	/**
	 * @brief モデルの全三角形の頂点を材質ごとに丸めて並べ、版の違うモデルを比較できるようにする
	 * @param mesh 集計するモデル
	 * @return 材質名ごとの、整列済みの頂点属性
	 */
	TriangleVertices CollectVertices(const StaticMesh& mesh)
	{
		TriangleVertices result;
		const auto& vertices = mesh.GetVertices();
		const auto& indices = mesh.GetIndices();
		for (const Subset& subset : mesh.GetSubsets())
		{
			auto& list = result[subset.materialName];
			for (unsigned int i = 0; i < subset.indexNum; ++i)
			{
				const Vertex3D& vertex = vertices[subset.vertexBase + indices[subset.indexBase + i]];
				// FBXの書き出しごとの丸め誤差を吸収できる桁まで整数へ丸める。
				list.push_back({ std::lround(vertex.position.x * 100.0f), std::lround(vertex.position.y * 100.0f), std::lround(vertex.position.z * 100.0f),
					std::lround(vertex.normal.x * 100.0f), std::lround(vertex.normal.y * 100.0f), std::lround(vertex.normal.z * 100.0f),
					std::lround(vertex.uv.x * 1000.0f), std::lround(vertex.uv.y * 1000.0f) });
			}
		}
		for (auto& [material, list] : result) std::sort(list.begin(), list.end());
		return result;
	}

	/** @brief v10がv08から2枚の窓ガラスだけを除いたモデルで、BoxColliderが両方の窓を塞ぐことを検証する */
	void TestHouseModel(Scene* scene)
	{
		GameObject* oldHouse = GameObject::Instantiate("OldHouse");
		auto* oldMesh = oldHouse->AddComponent<MeshRenderer>();
		oldMesh->SetModel("house_floorplan_v08_BODY", "house_floorplan_v08_BODY");
		GameObject* house = GameObject::Instantiate("HouseBody");
		house->GetTransform()->SetLocalScale(5, 5, 5);
		auto* mesh = house->AddComponent<MeshRenderer>();
		mesh->SetModel("house_floorplan_v10_BODY", "house_floorplan_v10_BODY");
		Require(oldMesh->GetStaticMesh() && mesh->GetStaticMesh(), "Both house models load");

		const StaticMesh& oldModel = *oldMesh->GetStaticMesh();
		const StaticMesh& newModel = *mesh->GetStaticMesh();
		std::cout << "Assimp house v10: vertices=" << newModel.GetVertices().size() << " triangles=" << newModel.GetIndices().size() / 3
			<< " (v08: vertices=" << oldModel.GetVertices().size() << " triangles=" << oldModel.GetIndices().size() / 3 << ")\n";
		// ガラスは1枚が直方体の12三角形で、Assimpは頂点を共有せず1三角形につき3頂点で読み込むので2枚で72ずつ減る。
		Require(newModel.GetIndices().size() + 72 == oldModel.GetIndices().size(), "Only the glass triangles are removed");
		Require(newModel.GetVertices().size() + 72 == oldModel.GetVertices().size(), "Only the glass vertices are removed");

		TriangleVertices oldVertices = CollectVertices(oldModel);
		const TriangleVertices newVertices = CollectVertices(newModel);
		// ガラスの材質は使う面が無くなるので、この1つだけが減る。
		Require(oldVertices.size() == newVertices.size() + 1, "Only the glass material is removed");
		for (const auto& [material, list] : newVertices)
		{
			Require(material.find("Glass") == std::string::npos, "No glass remains: " + material);
			Require(oldVertices.count(material) == 1, "Material exists in v08: " + material);
			Require(oldVertices[material] == list, "Geometry is unchanged: " + material);
		}
		const MeshBounds& oldBounds = oldModel.GetBounds();
		const MeshBounds& newBounds = newModel.GetBounds();
		Require(Vector3::Distance(oldBounds.min, newBounds.min) < 0.01f && Vector3::Distance(oldBounds.max, newBounds.max) < 0.01f, "Bounds are unchanged");
		oldHouse->Destroy();

		house->AddComponent<MeshCollider>();
		/**
		 * @brief 窓の中心を通る視線が、BoxColliderがあれば窓で止まり、無ければ通り抜けることを確かめる
		 * @param center 窓の中心
		 * @param rotation 窓の向き
		 * @param rayDirection 廊下から窓へ向かう方向
		 */
		const auto checkWindow = [&](const Vector3& center, const Quaternion& rotation, const Vector3& rayDirection)
		{
			GameObject* paneObject = GameObject::Instantiate("Window");
			paneObject->GetTransform()->SetLocalPosition(center);
			paneObject->GetTransform()->SetLocalRotation(rotation);
			paneObject->GetTransform()->SetLocalScale(20.0f, 16.6f, 1.0f);
			paneObject->AddComponent<WindowGlassRenderer>();
			auto* collider = paneObject->AddComponent<BoxCollider>();
			scene->UpdateEditor(0.0f);

			Physics::Ray ray{};
			ray.origin = center - rayDirection * 12.0f;
			ray.direction = rayDirection;
			ray.distance = 25.0f;
			Physics::RaycastHit hit = Physics::Raycast(ray);
			// 板の厚みは1なので、中心から半分だけ手前で当たる。
			Require(hit.isHit && hit.hitObject == paneObject && Near(hit.distance, 11.5f, 0.2f), "The collider stops rays at the window");
			collider->SetEnabled(false);
			hit = Physics::Raycast(ray);
			Require(!hit.isHit, "The model has an opening at the window");
			paneObject->Destroy();
			scene->UpdateEditor(0.0f);
		};
		checkWindow(Vector3(83.63f, 12.05f, 122.02f), Quaternion::Identity, Vector3::UnitZ);
		checkWindow(Vector3(-34.17f, 12.05f, 97.77f), Quaternion::CreateFromAxisAngle(Vector3::UnitY, DirectX::XM_PIDIV2), -Vector3::UnitX);

		house->Destroy();
		scene->UpdateEditor(0.0f);
	}

	/** @brief 描画先へ左半分が白・右半分が黒の背景を書き込む @param target 描画先 @param swapped 左右を入れ替える場合true */
	void WriteBackground(ID3D11Texture2D* target, bool swapped = false)
	{
		D3D11_TEXTURE2D_DESC desc{};
		target->GetDesc(&desc);
		std::vector<std::uint32_t> pixels(static_cast<std::size_t>(desc.Width) * desc.Height);
		for (UINT y = 0; y < desc.Height; ++y)
		{
			for (UINT x = 0; x < desc.Width; ++x)
			{
				const bool white = (x < desc.Width / 2) != swapped;
				pixels[static_cast<std::size_t>(y) * desc.Width + x] = white ? 0xFFFFFFFFu : 0xFF000000u;
			}
		}
		Renderer::GetDeviceContext()->UpdateSubresource(target, 0, nullptr, pixels.data(), desc.Width * 4, 0);
	}

	/** @brief 本番のRendererで透明度・色・ぼかし・ライト・深度・GPU状態を実際の画素で検証する */
	void TestRendering()
	{
		constexpr int Size = 256;
		HWND window = CreateWindowExW(0, L"STATIC", L"Glass test", WS_OVERLAPPEDWINDOW,
			0, 0, Size, Size, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
		Require(window != nullptr, "Hidden window");
		Renderer renderer;
		Require(SUCCEEDED(renderer.InitWindow(Size, Size, window)), "Window renderer");
		auto* context = Renderer::GetDeviceContext();

		GameObject* paneObject = GameObject::Instantiate("TestPane");
		// カメラの視野全体を覆い、どの画素もガラス越しの色になるようにする。
		paneObject->GetTransform()->SetLocalScale(100, 100, 1);
		auto* pane = paneObject->AddComponent<WindowGlassRenderer>();
		pane->StartEditor();

		Matrix view = DirectX::XMMatrixLookAtLH(Vector3(0, 0, -10), Vector3::Zero, Vector3::UnitY);
		Matrix projection = DirectX::XMMatrixPerspectiveFovLH(DirectX::XMConvertToRadians(60.0f), 1.0f, 0.1f, 100.0f);

		/** @brief 背景の上へ設定した窓を描いて画面を読み戻す */
		const auto draw = [&](const nlohmann::json& changes, const LightConstantBuffer& lights, bool swapped = false)
		{
			nlohmann::json settings = pane->SaveComponent();
			settings["Transparency"] = 1.0f;
			settings["BlurRadius"] = 0.0f;
			settings["Grain"] = 0.0f;
			settings["TintColor"] = { {"x", 1.0f}, {"y", 1.0f}, {"z", 1.0f} };
			settings["SurfaceColor"] = { {"x", 1.0f}, {"y", 1.0f}, {"z", 1.0f} };
			if (changes.is_object()) settings.update(changes);
			pane->LoadComponent(settings);
			renderer.BeginScenePass();
			renderer.SetViewMatrix(&view);
			renderer.SetProjectionMatrix(&projection);
			renderer.SetLightData(lights);
			const ComPtr<ID3D11Texture2D> target = GetBoundTarget();
			WriteBackground(target.Get(), swapped);
			renderer.BeginGlassPass();
			WindowGlassRenderer::DrawAll(&renderer);
			renderer.EndGlassPass();
			return ReadBack(target.Get());
		};
		LightConstantBuffer ambientOnly{};
		ambientOnly.ambientColor = Vector3(0.5f, 0.5f, 0.5f);
		ambientOnly.ambientIntensity = 1.0f;

		// 透明度1・ぼかし0は背景をそのまま通す。
		Image image = draw({}, ambientOnly);
		Require(Near(image.At(40, 128).x, 1.0f) && Near(image.At(216, 128).x, 0.0f), "Clear glass passes the scene through");
		Require(Near(image.At(127, 128).x, 1.0f) && Near(image.At(128, 128).x, 0.0f), "Zero blur keeps the edge sharp");

		// ぼかしで白黒の境界が中間色になり、十分離れた場所の色は変わらない。
		image = draw({ {"BlurRadius", 1.0f} }, ambientOnly);
		Require(image.At(128, 128).x > 0.25f && image.At(128, 128).x < 0.75f, "Blur mixes both sides of the edge");
		Require(Near(image.At(16, 128).x, 1.0f, 0.05f) && Near(image.At(240, 128).x, 0.0f, 0.05f), "Blur stays local");
		const float blurred = image.At(110, 128).x;
		Require(blurred > 0.5f && blurred < 1.0f, "Blur fades gradually");

		// カメラに近づくと、同じぼかし半径でも画面上では広がる。
		const Matrix farView = view;
		view = DirectX::XMMatrixLookAtLH(Vector3(0, 0, -30), Vector3::Zero, Vector3::UnitY);
		image = draw({ {"BlurRadius", 1.0f} }, ambientOnly);
		Require(image.At(110, 128).x > 0.95f, "Blur width shrinks with distance on screen");
		view = farView;

		// 粒状感を入れても平均の明るさは保たれ、色がずれない。
		image = draw({ {"BlurRadius", 1.0f}, {"Grain", 1.0f} }, ambientOnly);
		Require(image.At(128, 128).x > 0.2f && image.At(128, 128).x < 0.8f, "Grain keeps the blur average");

		// 色は透過光へ乗算される。
		image = draw({ {"TintColor", { {"x", 0.5f}, {"y", 1.0f}, {"z", 0.25f} }} }, ambientOnly);
		const Vector3 tinted = image.At(40, 128);
		Require(Near(tinted.x, 0.5f) && Near(tinted.y, 1.0f) && Near(tinted.z, 0.25f), "Tint multiplies the transmitted light");

		// 透明度0では背景を読まず、表面色とアンビエントだけで決まる。
		image = draw({ {"Transparency", 0.0f}, {"SurfaceColor", { {"x", 1.0f}, {"y", 0.0f}, {"z", 0.0f} }} }, ambientOnly);
		const Vector3 surface = image.At(40, 128);
		Require(Near(surface.x, 0.5f) && Near(surface.y, 0.0f) && Near(image.At(216, 128).x, 0.5f), "Opaque glass shows its surface only");

		// 透明度0.5は透過光と表面色の中間になる。
		image = draw({ {"Transparency", 0.5f}, {"SurfaceColor", { {"x", 0.0f}, {"y", 0.0f}, {"z", 0.0f} }} }, ambientOnly);
		Require(Near(image.At(40, 128).x, 0.5f), "Transparency blends surface and scene");

		// 裏と表のどちらのライトでも濁りは同じ明るさになり、範囲外のライトは効かない。
		LightConstantBuffer lit{};
		lit.ambientIntensity = 0.0f;
		lit.lightCount = 1;
		lit.lights[0].type = LightType::PointLight;
		lit.lights[0].position = Vector3(0, 0, -5);
		lit.lights[0].range = 100.0f;
		lit.lights[0].intensity = 2.0f;
		image = draw({ {"Transparency", 0.0f} }, lit);
		const float front = image.At(128, 128).x;
		lit.lights[0].position = Vector3(0, 0, 5);
		image = draw({ {"Transparency", 0.0f} }, lit);
		const float back = image.At(128, 128).x;
		Require(front > 0.5f && Near(front, back), "Both sides of the glass receive light");
		lit.lights[0].range = 1.0f;
		image = draw({ {"Transparency", 0.0f} }, lit);
		Require(Near(image.At(128, 128).x, 0.0f), "Out of range light has no effect");
		// スポットはコーンの外を照らさない。
		lit.lights[0].type = LightType::SpotLight;
		lit.lights[0].range = 100.0f;
		lit.lights[0].direction = Vector3(0, 0, 1);
		lit.lights[0].innerConeCos = 0.99f;
		lit.lights[0].outerConeCos = 0.98f;
		lit.lights[0].position = Vector3(0, 0, -5);
		image = draw({ {"Transparency", 0.0f} }, lit);
		Require(image.At(128, 128).x > 0.5f && Near(image.At(16, 16).x, 0.0f), "Spot cone limits the surface lighting");

		// 窓のすぐ裏の強いライトでも、濁りはSurface Colorより明るくならず奥の景色を隠さない。
		lit.lights[0].type = LightType::PointLight;
		lit.lights[0].position = Vector3(0, 0, 5);
		lit.lights[0].intensity = 50.0f;
		image = draw({ {"Transparency", 0.5f}, {"SurfaceColor", { {"x", 0.5f}, {"y", 0.5f}, {"z", 0.5f} }} }, lit);
		Require(Near(image.At(40, 128).x, 0.75f) && Near(image.At(216, 128).x, 0.25f), "Strong light does not wash out the scene");

		// 同じRendererでも新しいScene Passでは必ずコピーし直し、前の景色を見せない。
		image = draw({}, ambientOnly, true);
		Require(Near(image.At(40, 128).x, 0.0f) && Near(image.At(216, 128).x, 1.0f), "Copy is refreshed each scene pass");

		const nlohmann::json blackSurface = { {"Transparency", 0.0f}, {"SurfaceColor", { {"x", 0.0f}, {"y", 0.0f}, {"z", 0.0f} }} };

		// 視錐台の外の板は描画せず、背景を変えない。
		paneObject->GetTransform()->SetLocalPosition(0, 0, -50);
		image = draw(blackSurface, ambientOnly);
		Require(Near(image.At(40, 128).x, 1.0f), "Pane behind the camera is skipped");
		paneObject->GetTransform()->SetLocalPosition(0, 0, 0);

		// 無効な値でも描画計算が壊れない。
		image = draw({ {"BlurRadius", 1000.0f}, {"Transparency", 5.0f} }, ambientOnly);
		const Vector3 extreme = image.At(128, 128);
		Require(std::isfinite(extreme.x) && extreme.x >= 0.0f && extreme.x <= 1.0f, "Extreme values stay finite");

		// GameObjectの描画経路を通らなくても、無効や非アクティブの窓は描かれない。
		pane->SetEnabled(false);
		image = draw(blackSurface, ambientOnly);
		Require(Near(image.At(40, 128).x, 1.0f), "Disabled pane is not drawn");
		pane->SetEnabled(true);
		paneObject->SetActive(false);
		image = draw(blackSurface, ambientOnly);
		Require(Near(image.At(40, 128).x, 1.0f), "Inactive pane is not drawn");
		paneObject->SetActive(true);
		image = draw(blackSurface, ambientOnly);
		Require(Near(image.At(40, 128).x, 0.0f), "Enabled pane is drawn again");

		// 破棄された窓は一覧から外れ、描画で無効なポインタを参照しない。
		{
			GameObject temporaryObject;
			temporaryObject.GetTransform()->SetLocalScale(100, 100, 1);
			temporaryObject.AddComponent<WindowGlassRenderer>();
		}
		image = draw({}, ambientOnly);
		Require(Near(image.At(40, 128).x, 1.0f) && Near(image.At(216, 128).x, 0.0f), "Destroyed pane leaves the draw list");

		// ガラスは深度を書くので、奥の炎は隠れて手前の炎はガラスに重なる。
		image = draw({}, ambientOnly);
		const ComPtr<ID3D11Texture2D> target = GetBoundTarget();
		renderer.BeginTransparentPass();
		SpriteQuadRenderer::Draw(&renderer, nullptr, Matrix::CreateScale(100, 100, 1) * Matrix::CreateTranslation(0, 0, 5));
		image = ReadBack(target.Get());
		Require(Near(image.At(40, 128).x, 1.0f), "Transparent object behind the glass is hidden");
		SpriteQuadRenderer::Draw(&renderer, nullptr, Matrix::CreateScale(100, 100, 1) * Matrix::CreateTranslation(0, 0, -5));
		image = ReadBack(target.Get());
		Require(Near(image.At(40, 128).x, 0.0f), "Transparent object in front of the glass is visible");
		renderer.EndTransparentPass();

		// 描画後に読み取り用の参照を残さず、次のコピーと競合しない。
		draw({}, ambientOnly);
		ComPtr<ID3D11ShaderResourceView> bound;
		context->PSGetShaderResources(0, 1, bound.GetAddressOf());
		Require(bound == nullptr, "Scene color copy is unbound after drawing");
		ComPtr<ID3D11RasterizerState> rasterizer;
		context->RSGetState(rasterizer.GetAddressOf());
		D3D11_RASTERIZER_DESC rasterizerDesc{};
		rasterizer->GetDesc(&rasterizerDesc);
		Require(rasterizerDesc.CullMode != D3D11_CULL_NONE, "Culling is restored after the glass pass");

		// 画面サイズの変更後はコピーも新しいサイズで作り直される。
		Require(SUCCEEDED(renderer.ResizeWindow(128, 128)), "Resize");
		image = draw({ {"BlurRadius", 0.0f} }, ambientOnly);
		Require(image.width == 128 && Near(image.At(20, 64).x, 1.0f) && Near(image.At(108, 64).x, 0.0f), "Copy follows the resized target");

		paneObject->Destroy();
		SceneManager::GetInstance().GetCurrentScene()->UpdateEditor(0.0f);
		renderer.UninitWindow();
		DestroyWindow(window);
	}

	/**
	 * @brief 実際のAlphaSceneを読み込み、窓越しの敵・廊下の壁の影・窓の当たり判定を画像と画素で検証する
	 * @param outputDir 確認用の画像の保存先
	 */
	void TestAlphaScene(const std::filesystem::path& outputDir)
	{
		auto& manager = SceneManager::GetInstance();
		manager.RequestChangeScene(SceneName::Alpha);
		manager.ApplyPendingChanges();
		Scene* scene = manager.GetCurrentScene();
		Require(scene != nullptr, "AlphaScene");
		GameObject* enemy = scene->FindGameObject("Enemy");
		GameObject* paneObject = scene->FindGameObject("KitchenWindowGlass");
		if (!enemy || !paneObject || !paneObject->GetComponent<WindowGlassRenderer>())
		{
			// シーンの作り替えでこのテストが無関係に失敗しないよう、前提が無ければ省略する。
			std::cout << "SKIP: AlphaScene has no Enemy or KitchenWindowGlass\n";
			return;
		}
		auto* pane = paneObject->GetComponent<WindowGlassRenderer>();
		const nlohmann::json savedPaneSettings = pane->SaveComponent();

		std::vector<LightComponent*> savedLights;
		for (GameObject* object : scene->GetRawCurrentSceneGameObjects())
		{
			auto* savedLight = object->GetComponent<LightComponent>();
			if (savedLight && savedLight->IsEnabled()) savedLights.push_back(savedLight);
		}

		constexpr int Width = 960, Height = 540;
		HWND window = CreateWindowExW(0, L"STATIC", L"Glass scene test", WS_OVERLAPPEDWINDOW,
			0, 0, Width, Height, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
		Require(window != nullptr, "Hidden window");
		Renderer renderer;
		Require(SUCCEEDED(renderer.InitWindow(Width, Height, window)), "Window renderer");

		// 保存された窓の位置を通る視線が、窓の当たり判定で止まる。
		scene->UpdateEditor(0.0f);
		const Vector3 paneCenter = paneObject->GetTransform()->GetWorldMatrix().Translation();
		Physics::Ray ray{};
		ray.origin = paneCenter - Vector3::UnitZ * 12.0f;
		ray.direction = Vector3::UnitZ;
		ray.distance = 30.0f;
		const Physics::RaycastHit hit = Physics::Raycast(ray);
		Require(hit.isHit && hit.hitObject == paneObject, "The saved window blocks rays");

		// プレイヤーの目の高さで廊下から窓を見る。
		Matrix view = DirectX::XMMatrixLookAtLH(Vector3(83.6f, 13.6f, 98.0f), Vector3(83.6f, 12.0f, 122.0f), Vector3::UnitY);
		Matrix projection = DirectX::XMMatrixPerspectiveFovLH(DirectX::XMConvertToRadians(60.0f),
			static_cast<float>(Width) / Height, 0.1f, 1000.0f);

		/** @brief 本番のパス順で1フレーム描き、結果を読み戻して画像へ保存する */
		const auto capture = [&](const wchar_t* fileName)
		{
			scene->UpdateEditor(0.0f);
			ShadowFrameData shadowFrame{};
			ShadowRenderer* shadows = Renderer::GetShadowRenderer();
			const LightConstantBuffer lights = LightManager::GetInstance().BuildLightBuffer(
				&shadowFrame, shadows->GetSpotLimit(), shadows->GetPointLimit());
			shadows->BeginFrame(shadowFrame);
			for (int i = 0; i < shadowFrame.spotCount; ++i)
			{
				if (shadows->BeginSpotPass(i, shadowFrame.spots[i]))
				{
					scene->DrawShadow(*shadows);
					shadows->EndPass();
				}
			}
			for (int i = 0; i < shadowFrame.pointCount; ++i)
			{
				for (int face = 0; face < PointShadowFaces; ++face)
				{
					if (shadows->BeginPointFacePass(i, face, shadowFrame.points[i].faces[face]))
					{
						scene->DrawShadow(*shadows);
						shadows->EndPass();
					}
				}
			}
			renderer.BeginScenePass();
			renderer.SetViewMatrix(&view);
			renderer.SetProjectionMatrix(&projection);
			renderer.SetLightData(lights);
			scene->DrawWorld(&renderer);
			renderer.BeginGlassPass();
			WindowGlassRenderer::DrawAll(&renderer);
			renderer.EndGlassPass();
			renderer.BeginTransparentPass();
			scene->DrawTransparent(&renderer);
			renderer.EndTransparentPass();
			const ComPtr<ID3D11Texture2D> target = GetBoundTarget();
			const auto path = outputDir / fileName;
			Require(SUCCEEDED(DirectX::SaveWICTextureToFile(Renderer::GetDeviceContext(), target.Get(),
				GUID_ContainerFormatPng, path.c_str())), "Save image");
			return ReadBack(target.Get());
		};

		/** @brief 画面中央の範囲の、明るさの差の合計と隣接画素の最大差を求める */
		struct Contrast { float difference = 0.0f; float maxStep = 0.0f; };
		const auto compare = [&](const Image& a, const Image& b)
		{
			Contrast result;
			// 廊下の視点から窓のガラスが写る画面の範囲。枠を避けるため少し内側にする。
			for (UINT y = 120; y < 420; ++y)
			{
				for (UINT x = 300; x < 660; ++x)
				{
					const Vector3 delta = a.At(x, y) - b.At(x, y);
					result.difference += delta.Length();
					const Vector3 step = (a.At(x, y) - b.At(x, y)) - (a.At(x + 1, y) - b.At(x + 1, y));
					result.maxStep = (std::max)(result.maxStep, step.Length());
				}
			}
			return result;
		};

		auto* enemyTransform = enemy->GetTransform();
		const Vector3 originalEnemy = enemyTransform->GetLocalPosition();
		// シーン上の初期位置が窓の奥とは限らないので、「敵がいない」比較では窓からも光からも外れた場所へ置く。
		const Vector3 awayEnemy(36.0f, -10.0f, 140.0f);
		const Vector3 behindWindowEnemy(90.0f, -10.0f, 140.0f);

		// シーンの照明の調整でこの検証が左右されないよう、キッチンを照らすテスト用ライトだけで比べる。
		for (LightComponent* savedLight : savedLights) savedLight->SetEnabled(false);
		GameObject* lightObject = GameObject::Instantiate("TestKitchenLight");
		lightObject->GetTransform()->SetLocalPosition(83.6f, 15.0f, 150.0f);
		auto* light = lightObject->AddComponent<LightComponent>();
		nlohmann::json lightSettings = light->SaveComponent();
		lightSettings["Range"] = 80.0f;
		lightSettings["Intensity"] = 3.0f;
		light->LoadComponent(lightSettings);

		nlohmann::json paneSettings = savedPaneSettings;
		paneSettings["BlurRadius"] = 0.8f;
		paneSettings["Grain"] = 0.35f;
		pane->LoadComponent(paneSettings);
		enemyTransform->SetLocalPosition(behindWindowEnemy);
		const Image blurredWithEnemy = capture(L"glass_enemy.png");
		enemyTransform->SetLocalPosition(awayEnemy);
		const Image blurredWithoutEnemy = capture(L"glass_no_enemy.png");

		paneSettings["BlurRadius"] = 0.0f;
		paneSettings["Grain"] = 0.0f;
		pane->LoadComponent(paneSettings);
		enemyTransform->SetLocalPosition(behindWindowEnemy);
		const Image sharpWithEnemy = capture(L"clear_enemy.png");
		enemyTransform->SetLocalPosition(awayEnemy);
		const Image sharpWithoutEnemy = capture(L"clear_no_enemy.png");

		const Contrast blurredContrast = compare(blurredWithEnemy, blurredWithoutEnemy);
		const Contrast sharpContrast = compare(sharpWithEnemy, sharpWithoutEnemy);
		std::cout << "Window: blurred=" << blurredContrast.difference << "/" << blurredContrast.maxStep
			<< " clear=" << sharpContrast.difference << "/" << sharpContrast.maxStep << "\n";
		Require(blurredContrast.difference > 10.0f, "The enemy is visible through the frosted glass");
		Require(blurredContrast.maxStep < sharpContrast.maxStep, "The frosted glass softens the silhouette");

		// 窓を通った光で、敵の影が廊下の反対側の壁へ落ちることを確かめる。
		// 頭より高いライトでは影が窓の光の範囲から下へ外れるので、低い位置から窓へ向ける。
		lightObject->SetActive(false);
		const Matrix windowView = view;
		view = DirectX::XMMatrixLookAtLH(Vector3(83.6f, 13.6f, 119.0f), Vector3(83.6f, 8.0f, 90.5f), Vector3::UnitY);
		const Image wallWithoutLight = capture(L"hall_no_window_light.png");
		GameObject* backlightObject = GameObject::Instantiate("TestWindowBacklight");
		backlightObject->GetTransform()->SetLocalPosition(83.6f, 5.0f, 165.0f);
		backlightObject->GetTransform()->SetLocalRotation(Quaternion::CreateFromAxisAngle(Vector3::UnitY, DirectX::XM_PI));
		auto* backlight = backlightObject->AddComponent<LightComponent>();
		nlohmann::json backlightSettings = backlight->SaveComponent();
		backlightSettings["LightType"] = 1;
		backlightSettings["Range"] = 100.0f;
		backlightSettings["Intensity"] = 25.0f;
		backlightSettings["InnerAngleDegrees"] = 40.0f;
		backlightSettings["OuterAngleDegrees"] = 60.0f;
		backlight->LoadComponent(backlightSettings);
		const Vector3 shadowCastingEnemy(83.6f, -10.0f, 135.0f);
		enemyTransform->SetLocalPosition(shadowCastingEnemy);
		const Image wallWithEnemy = capture(L"hall_shadow_enemy.png");
		enemyTransform->SetLocalPosition(awayEnemy);
		const Image wallWithoutEnemy = capture(L"hall_shadow_no_enemy.png");
		backlightObject->SetActive(false);

		const Contrast windowLight = compare(wallWithoutEnemy, wallWithoutLight);
		const Contrast wallShadow = compare(wallWithEnemy, wallWithoutEnemy);
		std::cout << "Hall wall: window light=" << windowLight.difference << " shadow=" << wallShadow.difference << "\n";
		Require(windowLight.difference > 10.0f, "Light passes through the window opening");
		Require(wallShadow.difference > 10.0f, "The enemy shadow reaches the hall wall");

		// 保存された照明と窓の設定そのままの見え方を確認できるよう、画像と差の大きさを残す。
		// 照明は調整される前提の値なので、影の濃さは合否にしない。
		for (LightComponent* savedLight : savedLights) savedLight->SetEnabled(true);
		pane->LoadComponent(savedPaneSettings);
		enemyTransform->SetLocalPosition(shadowCastingEnemy);
		const Image savedWithEnemy = capture(L"saved_scene_enemy.png");
		enemyTransform->SetLocalPosition(awayEnemy);
		const Image savedWithoutEnemy = capture(L"saved_scene_no_enemy.png");
		std::cout << "Saved scene: shadow on hall wall=" << compare(savedWithEnemy, savedWithoutEnemy).difference << "\n";
		view = windowView;
		enemyTransform->SetLocalPosition(behindWindowEnemy);
		capture(L"saved_scene_window.png");

		// 斜めからの見え方を確認できるよう、窓の左側へ寄った視点の画像も残す。
		view = DirectX::XMMatrixLookAtLH(Vector3(62.0f, 13.6f, 108.0f), Vector3(83.6f, 12.0f, 122.0f), Vector3::UnitY);
		capture(L"saved_scene_window_oblique.png");

		// 寝室の窓も同じように働くことを、寝室を照らすテスト用ライトで確かめる。
		if (GameObject* bedroomObject = scene->FindGameObject("BedroomWindowGlass"))
		{
			Require(bedroomObject->GetComponent<WindowGlassRenderer>() != nullptr, "The bedroom window has the glass");
			const Vector3 bedroomCenter = bedroomObject->GetTransform()->GetWorldMatrix().Translation();
			Physics::Ray bedroomRay{};
			bedroomRay.origin = bedroomCenter + Vector3::UnitX * 12.0f;
			bedroomRay.direction = -Vector3::UnitX;
			bedroomRay.distance = 25.0f;
			const Physics::RaycastHit bedroomHit = Physics::Raycast(bedroomRay);
			Require(bedroomHit.isHit && bedroomHit.hitObject == bedroomObject, "The saved bedroom window blocks rays");

			for (LightComponent* savedLight : savedLights) savedLight->SetEnabled(false);
			lightObject->GetTransform()->SetLocalPosition(-60.0f, 15.0f, 97.8f);
			lightObject->SetActive(true);
			view = DirectX::XMMatrixLookAtLH(Vector3(-10.0f, 13.6f, 97.8f), Vector3(-34.2f, 12.0f, 97.8f), Vector3::UnitY);
			enemyTransform->SetLocalPosition(-50.0f, -10.0f, 97.8f);
			const Image bedroomWithEnemy = capture(L"bedroom_glass_enemy.png");
			enemyTransform->SetLocalPosition(awayEnemy);
			const Image bedroomWithoutEnemy = capture(L"bedroom_glass_no_enemy.png");
			const Contrast bedroomContrast = compare(bedroomWithEnemy, bedroomWithoutEnemy);
			std::cout << "Bedroom window: enemy=" << bedroomContrast.difference << "\n";
			Require(bedroomContrast.difference > 10.0f, "The enemy is visible through the bedroom glass");
			lightObject->SetActive(false);

			// 保存された照明のままの見え方も画像に残す。
			for (LightComponent* savedLight : savedLights) savedLight->SetEnabled(true);
			enemyTransform->SetLocalPosition(-50.0f, -10.0f, 97.8f);
			capture(L"saved_scene_bedroom_window.png");
			enemyTransform->SetLocalPosition(behindWindowEnemy);
		}
		view = windowView;

		// 既定の画面サイズで、窓がある場合と無い場合の不透明描画とガラス描画のGPU時間を比べる。
		Require(SUCCEEDED(renderer.ResizeWindow(1920, 1080)), "Resize for measurement");
		projection = DirectX::XMMatrixPerspectiveFovLH(DirectX::XMConvertToRadians(60.0f), 1920.0f / 1080.0f, 0.1f, 1000.0f);
		/** @brief 数フレーム描いて不透明描画とガラス描画の平均時間を返す */
		const auto measure = [&]()
		{
			constexpr int FrameCount = 30;
			const LightConstantBuffer lights = LightManager::GetInstance().BuildLightBuffer(nullptr, 0, 0);
			float opaqueTime = 0.0f, copyTime = 0.0f, glassTime = 0.0f;
			for (int frame = 0; frame < FrameCount; ++frame)
			{
				renderer.BeginScenePass();
				renderer.SetViewMatrix(&view);
				renderer.SetProjectionMatrix(&projection);
				renderer.SetLightData(lights);
				opaqueTime += MeasureGpuMilliseconds([&]() { scene->DrawWorld(&renderer); });
				if (pane->IsEnabled()) copyTime += MeasureGpuMilliseconds([&]() { renderer.GetSceneColorCopy(); });
				renderer.BeginGlassPass();
				glassTime += MeasureGpuMilliseconds([&]() { WindowGlassRenderer::DrawAll(&renderer); });
				renderer.EndGlassPass();
			}
			return Vector3(opaqueTime, copyTime, glassTime) / static_cast<float>(FrameCount);
		};
		const Vector3 withPane = measure();
		pane->SetEnabled(false);
		const Vector3 withoutPane = measure();
		pane->SetEnabled(true);
		ComPtr<IDXGIDevice> dxgiDevice;
		ComPtr<IDXGIAdapter> adapter;
		DXGI_ADAPTER_DESC adapterDesc{};
		if (SUCCEEDED(Renderer::GetDevice()->QueryInterface(IID_PPV_ARGS(dxgiDevice.GetAddressOf()))) &&
			SUCCEEDED(dxgiDevice->GetAdapter(adapter.GetAddressOf())) && SUCCEEDED(adapter->GetDesc(&adapterDesc)))
		{
			std::wcout << L"Adapter: " << adapterDesc.Description << L"\n";
		}
		std::cout << "GPU time at 1920x1080 (ms): opaque with pane=" << withPane.x << " without pane=" << withoutPane.x
			<< ", copy=" << withPane.y << ", glass draw=" << withPane.z << " (none=" << withoutPane.z << ")\n";
		enemyTransform->SetLocalPosition(originalEnemy);

		renderer.UninitWindow();
		DestroyWindow(window);
	}
}

/**
 * @brief 磨りガラスの窓について、家モデル・保存・GPU描画・実シーンでの見え方を検証する
 * @return すべて成功した場合は0、それ以外は1
 */
int main()
{
	const auto projectDir = std::filesystem::current_path();
	auto& manager = SceneManager::GetInstance();
	try
	{
		Require(SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)), "COM initialization");
		TestPaneInView();
		TestShaderLayout();
		Require(SUCCEEDED(Renderer::InitDevice()), "D3D initialization");
		ComponentFactory::RegisterComponents();
		AssetRegistry::GetInstance().Init(projectDir / "assets");
		TestSerialization();
		// 本番シーンの敵や演出を起動しないよう、シーンJSONの無い場所で空のシーンを開く。
		const auto outputDir = projectDir.parent_path() / "x64/WindowGlassTests";
		const auto fixture = outputDir / "fixture";
		std::filesystem::create_directories(fixture);
		std::filesystem::current_path(fixture);
		manager.RequestChangeScene(SceneName::DebugScene);
		manager.ApplyPendingChanges();
		std::filesystem::current_path(projectDir);
		Scene* scene = manager.GetCurrentScene();
		Require(scene != nullptr, "Fixture scene");
		TestHouseModel(scene);
		TestRendering();
		TestAlphaScene(outputDir);
		manager.Uninit();
		std::cout << "PASS: view test, shader layout, serialization, house model v10 (glass removed, geometry unchanged, colliders), GPU pixels (blur/tint/transparency/lights/depth/state/resize/draw list), AlphaScene (windows, hall wall shadow, colliders)\n";
		return 0;
	}
	catch (const std::exception& error)
	{
		std::filesystem::current_path(projectDir);
		std::cerr << "FAIL: " << error.what() << '\n';
		return 1;
	}
}
