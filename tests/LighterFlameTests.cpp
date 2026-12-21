#include "Component/Item/LighterFlameRenderer.h"
#include "Component/Item/LighterItem.h"
#include "Renderer.h"
#include "LightComponent.h"
#include "GameObject.h"
#include "Transform.h"
#include "SceneManager.h"
#include "ComponentFactory.h"
#include "Asset/AssetRegistry.h"
#include "Prefab/PrefabUtility.h"
#include "Prefab/PrefabInstance.h"
#include "SpriteQuadRenderer.h"
#include "TestSupport.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <vector>
#include "RuntimeTestSupport.h"

using namespace DirectX::SimpleMath;
using Microsoft::WRL::ComPtr;
using Flame = LighterFlameRenderer;

namespace
{
	bool Near(float a, float b, float tolerance = 0.0001f) { return std::fabs(a - b) < tolerance; }

	/** @brief 半透明パスの呼出対象をGPUなしで数える */
	class TransparentProbe : public Component
	{
		DECLARE_COMPONENT(TransparentProbe)
	public:
		explicit TransparentProbe(GameObject* owner) : Component(owner) {}
		int mDraws = 0;
		void DrawTransparent(Renderer*) override { ++mDraws; }
	};

	struct Fixture
	{
		GameObject* root;
		GameObject* flameObject;
		LighterItem* item;
		LightComponent* light;
		Flame* flame;
	};

	/** @brief 炎の子をライトより先に作り、子の走査順に依存しない実コンポーネントを組む @return 生成したライターのフィクスチャ */
	Fixture MakeFixture()
	{
		Fixture f{};
		f.root = GameObject::Instantiate("LighterTest");
		f.item = f.root->AddComponent<LighterItem>();
		f.flameObject = GameObject::Instantiate("LighterFlame");
		f.flameObject->GetTransform()->SetParent(f.root->GetTransform(), false);
		f.flame = f.flameObject->AddComponent<Flame>();
		GameObject* lightObject = GameObject::Instantiate("LighterFire");
		lightObject->GetTransform()->SetParent(f.root->GetTransform(), false);
		f.light = lightObject->AddComponent<LightComponent>();
		f.light->SetEnabled(false);
		f.light->SetIntensity(5.2f);
		return f;
	}

	/** @brief コマ番号とUV、ループの補間率、ゼロ速度や不正な設定の制限を検証する */
	void TestFrames()
	{
		const LighterFlameRenderer::FrameSample first = Flame::CalculateFrames(0, 18, 4, 4, 16);
		Require(first.frameA == 0 && first.frameB == 1 && Near(first.blend, 0), "First frame");
		const LighterFlameRenderer::FrameSample sample = Flame::CalculateFrames(5.5f / 18, 18, 4, 4, 16);
		Require(sample.frameA == 5 && sample.frameB == 6 && Near(sample.blend, 0.5f), "Fractional frame");
		Require(Near(sample.uvA.x, 0.25f) && Near(sample.uvA.y, 0.25f) && Near(sample.uvB.x, 0.5f)
			&& Near(sample.uvB.y, 0.25f) && Near(sample.uvScale.x, 0.25f) && Near(sample.uvScale.y, 0.25f), "Atlas UV");
		const LighterFlameRenderer::FrameSample last = Flame::CalculateFrames(15.5f / 18, 18, 4, 4, 16);
		Require(last.frameA == 15 && last.frameB == 0 && Near(last.blend, 0.5f)
			&& Near(last.uvA.x, 0.75f) && Near(last.uvA.y, 0.75f) && last.uvB == Vector2::Zero, "Last-to-first interpolation");
		Require(Flame::CalculateFrames(16.0f / 18, 18, 4, 4, 16).frameA == 0, "Loop wrap");
		const LighterFlameRenderer::FrameSample stopped = Flame::CalculateFrames(100, 0, 4, 4, 16);
		Require(stopped.frameA == 0 && Near(stopped.blend, 0), "Zero FPS");
		const LighterFlameRenderer::FrameSample invalid = Flame::CalculateFrames(std::numeric_limits<float>::quiet_NaN(), 18, 0, -1, 999);
		Require(invalid.frameA == 0 && invalid.frameB == 0 && invalid.uvScale == Vector2::One, "Invalid atlas is bounded");
	}

	/** @brief 横・斜め上・真上の正規直交性と投影方向、縮小下限、根元固定を検証する */
	void TestWorld()
	{
		const Vector3 anchor(2, 3, 4);
		const Vector2 size(0.18f, 0.5f);
		for (const Vector3 offset : { Vector3(0, 0, -4), Vector3(2, 4, -3), Vector3(0.00001f, 4, 0), Vector3(0, 4, 0) })
		{
			Vector3 normal = offset;
			normal.Normalize();
			// 真上の視線とカメラ上が平行にならないよう、カメラの上はZへ向ける。
			Matrix camera(Vector3::UnitX, Vector3::UnitZ, -normal);
			camera.Translation(anchor + offset);
			const Matrix world = Flame::CalculateWorld(anchor, size, camera, 0.9f, 0.35f);
			Vector3 right(world._11, world._12, world._13), up(world._21, world._22, world._23);
			Vector3 face(world._31, world._32, world._33);
			Require(std::isfinite(up.Length()) && std::isfinite(right.Length()) && std::isfinite(face.Length()), "Finite axes");
			Require(Near(right.Length(), size.x) && Near(face.Length(), 1), "Axis lengths");
			const float heightRatio = up.Length() / size.y;
			Require(heightRatio >= 0.35f - 0.00001f && heightRatio <= 1.00001f, "Minimum height ratio");
			right.Normalize(); up.Normalize();
			Require(std::fabs(right.Dot(up)) < 0.0001f && std::fabs(up.Dot(face)) < 0.0001f
				&& std::fabs(face.Dot(right)) < 0.0001f, "Orthogonal axes");
			Require(face.Dot(normal) > 0.9999f && right.Cross(up).Dot(normal) > 0.9999f, "Facing and cross product order");
			Vector3 projected = Vector3::UnitY - normal * normal.y;
			const float projectionLength = projected.Length();
			Require(Near(heightRatio, (std::max)(projectionLength, 0.35f)), "Projected height");
			if (projected.LengthSquared() >= 0.00000001f)
			{
				projected.Normalize();
				Require(up.Dot(projected) > 0.9999f, "Projected world up");
			}
			else Require(up.Dot(Vector3::UnitZ) > 0.9999f, "Overhead camera-up fallback");
			// V=0.9は中心原点の板ポリゴンではY=-0.4となる。縮小後もその点が芯へ一致する必要がある。
			const Vector3 root = Vector3::Transform(Vector3(0, -0.4f, 0), world);
			Require(Vector3::Distance(root, anchor) < 0.00001f, "Anchor cannot move");
		}
		Matrix coincident = Matrix::Identity;
		coincident.Translation(anchor);
		const Matrix world = Flame::CalculateWorld(anchor, size, coincident, 0.9f, 0.35f);
		Require(std::isfinite(world._11) && std::isfinite(world._22), "Coincident camera fallback");
	}

	/** @brief 実ライターで点火・即消火、決定的な揺れ、Edit・Pause表示、無効な親の除外を検証する @param scene 空の検証シーン */
	void TestRuntime(Scene* scene)
	{
		Fixture f = MakeFixture();
		scene->StartEditor();
		Require(f.item->FindFlameLight() == f.light && !f.item->IsLit() && !f.flame->ShouldDraw(), "Unlit and light lookup");
		f.flame->StartRuntime();
		Require(Near(f.flame->GetBaseLightIntensity(), 5.2f), "Scene intensity baseline");
		Require(f.item->Use({}) == ItemUseResult::Succeeded && f.item->IsLit(), "Use ignition");
		StepRuntime(f.flame, 0);
		Require(Near(f.flame->GetIgnitionProgress(), 0), "Ignition starts at zero");
		StepRuntime(f.flame, 0.06f);
		Require(f.flame->GetIgnitionProgress() > 0.5f && f.flame->GetIgnitionProgress() < 1, "Ease-out ignition");
		StepRuntime(f.flame, 0.06f);
		Require(Near(f.flame->GetIgnitionProgress(), 1), "Ignition duration");
		Require(f.item->Use({}) == ItemUseResult::Succeeded && !f.item->IsLit()
			&& !f.flame->ShouldDraw() && Near(f.flame->GetIgnitionProgress(), 0), "Immediate extinction without update");
		StepRuntime(f.flame, 0.01f);
		f.item->Use({}); StepRuntime(f.flame, 0);
		Require(Near(f.flame->GetIgnitionProgress(), 0), "Re-ignition reset");
		StepRuntime(f.flame, 0.2f);
		for (int step = 0; step < 6000; ++step)
		{
			const float flicker = Flame::CalculateFlicker(step * 0.01f, f.flame->GetPhase());
			Require(flicker >= -1.00001f && flicker <= 1.00001f, "Flicker bounds");
		}
		Require(Near(Flame::CalculateFlicker(0, 1), Flame::CalculateFlicker(60, 1)), "Flicker loop");
		Require(Flame::CalculatePhase("instance-a") != Flame::CalculatePhase("instance-b"), "Per-instance phase");
		for (int step = 0; step < 100; ++step)
		{
			StepRuntime(f.flame, 0.01f);
			Require(f.light->GetIntensity() >= 5.2f * 0.85f && f.light->GetIntensity() <= 5.2f * 1.15f, "Light flicker range");
		}
		const float time = f.flame->GetAnimationTime(), intensity = f.light->GetIntensity();
		f.flame->UpdateEditor(10);
		Require(Near(time, f.flame->GetAnimationTime()) && Near(intensity, f.light->GetIntensity())
			&& f.flame->GetFrameSample().frameA == 0 && Near(f.flame->GetFrameSample().blend, 0), "Edit/Pause freezes time, first frame and light");
		f.flame->LoadComponent({ {"LightFlickerAmount", 0.0f} });
		StepRuntime(f.flame, 0.1f);
		Require(Near(f.light->GetIntensity(), 5.2f), "Zero light flicker preserves baseline");
		Fixture other = MakeFixture();
		other.light->SetIntensity(1.0f); other.flame->StartRuntime();
		Require(!Near(other.flame->GetPhase(), f.flame->GetPhase()) && Near(other.flame->GetBaseLightIntensity(), 1), "Distinct phase and baseline");
		f.light->SetIntensity(200); Require(Near(f.light->GetIntensity(), 100), "Intensity maximum");
		f.light->SetIntensity(-1); Require(Near(f.light->GetIntensity(), 0), "Intensity minimum");
		TransparentProbe* probe = f.flameObject->AddComponent<TransparentProbe>();
		f.flameObject->DrawTransparentComponents(nullptr);
		Require(probe->mDraws == 1, "Transparent component dispatch");
		f.root->SetActive(false);
		f.flameObject->DrawTransparentComponents(nullptr);
		Require(probe->mDraws == 1 && !f.flame->ShouldDraw(), "Stowed parent excludes flame");
		f.root->SetActive(true); probe->SetEnabled(false);
		f.flameObject->DrawTransparentComponents(nullptr);
		Require(probe->mDraws == 1, "Disabled component excluded");
		TransparentProbe* ui = GameObject::Instantiate("UIProbe", GameObjectSpace::UI)->AddComponent<TransparentProbe>();
		probe->SetEnabled(true); scene->StartEditor();
		scene->DrawWorld(nullptr); scene->DrawTransparent(nullptr);
		Require(probe->mDraws == 2 && ui->mDraws == 0, "Scene transparent excludes UI");
		f.root->SetActive(false); other.root->SetActive(false);
	}

	/** @brief 非表示ウィンドウで実際の炎を描き、遮蔽・消灯とパスの状態復元をGPUで確認する @param scene 空の検証シーン */
	void TestRendering(Scene* scene)
	{
		ComPtr<ID3DBlob> code, errors;
		const HRESULT result = D3DCompileFromFile(L"Shader/FlamePixelShader.hlsl", nullptr, D3D_COMPILE_STANDARD_FILE_INCLUDE,
			"main", "ps_5_0", D3DCOMPILE_ENABLE_STRICTNESS, 0, &code, &errors);
		if (errors) std::cerr << static_cast<const char*>(errors->GetBufferPointer());
		Require(SUCCEEDED(result), "Strict ps_5_0 shader compilation");
		// ウィンドウ単位の行列バッファを本番と同じ初期化経路で作る。ウィンドウは表示しない。
		HWND window = CreateWindowExW(0, L"STATIC", L"Flame test", WS_OVERLAPPEDWINDOW,
			0, 0, 256, 256, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
		Require(window != nullptr, "Hidden window");
		Renderer renderer;
		Require(SUCCEEDED(renderer.InitWindow(256, 256, window)), "Window renderer initialization");
		ID3D11Device* device = Renderer::GetDevice();
		ID3D11DeviceContext* context = Renderer::GetDeviceContext();
		D3D11_TEXTURE2D_DESC desc{};
		desc.Width = desc.Height = 256; desc.MipLevels = desc.ArraySize = 1;
		desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM; desc.SampleDesc.Count = 1;
		desc.Usage = D3D11_USAGE_DEFAULT; desc.BindFlags = D3D11_BIND_RENDER_TARGET;
		ComPtr<ID3D11Texture2D> target, depth, readback;
		ComPtr<ID3D11RenderTargetView> targetView;
		ComPtr<ID3D11DepthStencilView> depthView;
		Require(SUCCEEDED(device->CreateTexture2D(&desc, nullptr, &target)), "Render target");
		Require(SUCCEEDED(device->CreateRenderTargetView(target.Get(), nullptr, &targetView)), "Render target view");
		desc.Usage = D3D11_USAGE_STAGING; desc.BindFlags = 0; desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
		Require(SUCCEEDED(device->CreateTexture2D(&desc, nullptr, &readback)), "Readback target");
		desc.Usage = D3D11_USAGE_DEFAULT; desc.BindFlags = D3D11_BIND_DEPTH_STENCIL; desc.CPUAccessFlags = 0;
		desc.Format = DXGI_FORMAT_D32_FLOAT;
		Require(SUCCEEDED(device->CreateTexture2D(&desc, nullptr, &depth)), "Depth target");
		Require(SUCCEEDED(device->CreateDepthStencilView(depth.Get(), nullptr, &depthView)), "Depth view");
		Fixture f = MakeFixture();
		f.flameObject->GetTransform()->SetLocalScale(2, 2, 1);
		f.light->SetEnabled(true); scene->StartEditor(); f.flame->UpdateEditor(0);
		Matrix view = DirectX::XMMatrixLookAtLH(Vector3(0, 0, -3), Vector3::Zero, Vector3::UnitY);
		Matrix projection = DirectX::XMMatrixOrthographicLH(4, 4, 0.1f, 10);
		/** @brief 描画先を読み戻して赤成分の合計を返す。描画なしは厳密にゼロとなる */
		auto render = [&](bool occluded)
		{
			renderer.BeginScenePass();
			renderer.SetViewMatrix(&view); renderer.SetProjectionMatrix(&projection);
			context->OMSetRenderTargets(1, targetView.GetAddressOf(), depthView.Get());
			const float black[4]{};
			context->ClearRenderTargetView(targetView.Get(), black);
			context->ClearDepthStencilView(depthView.Get(), D3D11_CLEAR_DEPTH, 1, 0);
			renderer.BeginTransparentPass();
			if (occluded)
			{
				// 不透明物体を炎より手前へ描き、その実際の深度で炎が隠れることを調べる。
				Renderer::SetDepthState(DepthState::ReadWrite);
				const Matrix wall = Matrix::CreateScale(4, 4, 1) * Matrix::CreateTranslation(0, 0, -1);
				SpriteQuadRenderer::Draw(&renderer, nullptr, wall);
				renderer.BeginTransparentPass();
			}
			Renderer::SetBlendState(BlendState::AlphaBlend);
			ComPtr<ID3D11BlendState> before, after;
			context->OMGetBlendState(before.GetAddressOf(), nullptr, nullptr);
			f.flame->DrawTransparent(&renderer);
			context->OMGetBlendState(after.GetAddressOf(), nullptr, nullptr);
			Require(before.Get() == after.Get(), "Flame restores blend state");
			ComPtr<ID3D11DepthStencilState> state;
			context->OMGetDepthStencilState(state.GetAddressOf(), nullptr);
			D3D11_DEPTH_STENCIL_DESC stateDesc{}; state->GetDesc(&stateDesc);
			Require(stateDesc.DepthEnable && stateDesc.DepthWriteMask == D3D11_DEPTH_WRITE_MASK_ZERO, "Transparent reads but never writes depth");
			renderer.EndTransparentPass();
			state.Reset(); context->OMGetDepthStencilState(state.GetAddressOf(), nullptr); state->GetDesc(&stateDesc);
			Require(stateDesc.DepthWriteMask == D3D11_DEPTH_WRITE_MASK_ALL, "Scene depth restored");
			ComPtr<ID3D11RasterizerState> raster;
			context->RSGetState(raster.GetAddressOf());
			D3D11_RASTERIZER_DESC rasterDesc{}; raster->GetDesc(&rasterDesc);
			Require(rasterDesc.CullMode == D3D11_CULL_BACK, "Scene culling restored");
			context->CopyResource(readback.Get(), target.Get());
			D3D11_MAPPED_SUBRESOURCE mapped{};
			Require(SUCCEEDED(context->Map(readback.Get(), 0, D3D11_MAP_READ, 0, &mapped)), "Readback map");
			std::uint64_t sum = 0;
			for (UINT y = 0; y < 256; ++y)
			{
				const unsigned char* row = static_cast<const std::uint8_t*>(mapped.pData) + y * mapped.RowPitch;
				for (UINT x = 0; x < 256; ++x) sum += row[x * 4];
			}
			context->Unmap(readback.Get(), 0);
			return sum;
		};
		Require(render(false) > 1000, "Lit flame produces pixels");
		Require(render(true) == 0, "Opaque wall hides flame");
		f.light->SetEnabled(false); Require(render(false) == 0, "Extinguished flame has no pixels");
		f.light->SetEnabled(true); f.root->SetActive(false);
		Require(render(false) == 0, "Stowed flame has no pixels");
		context->OMSetRenderTargets(0, nullptr, nullptr);
		renderer.UninitWindow(); DestroyWindow(window);
	}

	/** @brief 保存されたファイルを読み取り専用で取得する @param path JSONのパス @return JSONデータ */
	nlohmann::json ReadJson(const char* path)
	{
		std::ifstream file(path);
		Require(file.good(), "JSON fixture missing");
		return nlohmann::json::parse(file);
	}

	/**
	 * @brief 生成済みのライターの階層について、炎の配置・保存する Property・PrefabInstance の UUID 対応表を確認し、確認後にライターを無効にする
	 * @param root ライターのルート
	 * @param flameLocalID Prefab 内の炎の LocalId
	 * @param prefabObjectCount Prefab に含まれるルートと子オブジェクトの合計数。UUID 対応表の件数と比べる
	 * @details
	 * - ルート直下から炎を探し、レイヤー・Flame の有効状態・ローカル位置とスケールを確認する。
	 * - Flame の保存値を確認し、プレビュー用の値が保存されないことを確かめる。
	 * - UUID 対応表から炎を引けることと、件数が Prefab のオブジェクト数と一致することを確認する。
	 * - 確認を終えたライターを無効にする。
	 */
	void CheckHierarchy(GameObject* root, const std::string& flameLocalID, std::size_t prefabObjectCount)
	{
		Require(root && root->GetComponent<LighterItem>(), "Lighter root");
		GameObject* child = nullptr;
		for (GameObject* candidate : root->GetChildren()) if (candidate->GetName() == "LighterFlame") child = candidate;
		Require(child && child->GetParent() == root && static_cast<int>(child->GetLayer()) == 1, "Flame parent and layer");
		Flame* flame = child->GetComponent<Flame>();
		Require(flame && flame->IsEnabled(), "Flame component");
		Require(Vector3::Distance(child->GetTransform()->GetLocalPosition(), Vector3(0.0075f, 0.0415f, 0)) < 0.00001f
			&& Vector3::Distance(child->GetTransform()->GetLocalScale(), Vector3(0.018f, 0.032f, 1)) < 0.00001f, "Wick anchor and dimensions");
		const nlohmann::json properties = flame->SaveComponent();
		Require(properties["SpriteKey"] == "T_LighterFlame_Sheet_001" && properties["Columns"] == 4 && properties["Rows"] == 4
			&& properties["FrameCount"] == 16 && Near(properties["FramesPerSecond"], 18), "Atlas properties");
		Require(Near(properties["BaseAnchorV"], 0.9f) && Near(properties["MinViewHeightRatio"], 0.35f)
			&& Near(properties["IgnitionDuration"], 0.12f) && Near(properties["LightFlickerAmount"], 0.15f)
			&& Near(properties["FlickerAmount"], 0.12f) && Near(properties["Brightness"], 1.0f), "Effect properties");
		Require(!properties.contains("IgnitionProgress") && !properties.contains("CurrentFrame"), "Preview values are not serialized");
		const PrefabInstance* instance = root->GetComponent<PrefabInstance>();
		Require(instance && instance->GetPrefabName() == "LighterPrefab" && instance->GetObjectMap().at(flameLocalID) == child->GetUUID()
			&& instance->GetObjectMap().size() == prefabObjectCount, "Prefab UUID correspondence");
		root->SetActive(false);
	}

	/**
	 * @brief LighterPrefab から生成したインスタンスと、AlphaScene に保存済みのライターの両方で、炎の階層を確認する
	 * @param scene 読込先の検証シーン
	 * @details
	 * - 配布する LighterPrefab から炎の LocalId とオブジェクト数を取得し、Prefab から生成したインスタンスを確認する。
	 * - AlphaScene のライターと直下の子だけを読み込み、炎の階層とシーン固有のライト設定を確認する。
	 */
	void TestAssets(Scene* scene)
	{
		const nlohmann::json prefab = ReadJson("Json/Prefabs/LighterPrefab.prefab.json");
		const nlohmann::json& prefabObjects = prefab.at("Objects");
		// Grip などを追加しても炎を特定できるよう、保存順に依存せず名前から LocalId を取得する。
		const auto flameIt = std::find_if(prefabObjects.begin(), prefabObjects.end(),
			[](const nlohmann::json& object) { return object.at("Name") == "LighterFlame"; });
		Require(flameIt != prefabObjects.end(), "Prefab flame missing");
		const std::string flameLocalID = flameIt->at("Uuid").get<std::string>();
		GameObject* generated = PrefabUtility::InstantiatePrefab("LighterPrefab");
		scene->StartEditor();
		CheckHierarchy(generated, flameLocalID, prefabObjects.size());
		for (const char* path : { "Json/AlphaScene.json" })
		{
			const nlohmann::json json = ReadJson(path);
			const auto rootIt = std::find_if(json["Objects"].begin(), json["Objects"].end(),
				[](const nlohmann::json& object) { return object["Name"] == "Lighter"; });
			Require(rootIt != json["Objects"].end(), "Saved lighter missing");
			const std::string rootId = rootIt->at("Uuid").get<std::string>();
			// 敵や起床演出を起動せず、実シーンJSONからライターの階層をそのまま実ローダーへ渡す。
			nlohmann::json subtree = { {"Objects", nlohmann::json::array({*rootIt})} };
			for (const nlohmann::json& object : json["Objects"])
			{
				for (const nlohmann::json& component : object["Components"])
					if (component.value("Type", "") == "Transform" && component.value("ParentUUID", "") == rootId)
						subtree["Objects"].push_back(object);
			}
			scene->LoadSceneFromJson(subtree); scene->StartEditor();
			GameObject* root = scene->FindGameObjectByUUID(rootId);
			CheckHierarchy(root, flameLocalID, prefabObjects.size());
			const LightComponent* light = root->GetComponent<LighterItem>()->FindFlameLight();
			Require(light && Near(light->GetIntensity(), 1.0f)
				&& !light->IsEnabled() && Near(light->GetLightData().range, 60.0f), "Scene-specific light kept and initially unlit");
		}
	}
}

/** @brief GPUなしの計算と実Component、実シェーダー描画、保存データを検証する @return 成功なら0、失敗なら1 */
int main()
{
	const std::filesystem::path projectDir = std::filesystem::current_path();
	SceneManager& manager = SceneManager::GetInstance();
	try
	{
		TestFrames(); TestWorld();
		Require(SUCCEEDED(Renderer::InitDevice()), "D3D initialization");
		ComponentFactory::RegisterComponents();
		AssetRegistry::GetInstance().Init(projectDir / "assets");
		const std::filesystem::path fixture = projectDir.parent_path() / "x64/LighterFlameTests/fixture";
		std::filesystem::create_directories(fixture); std::filesystem::current_path(fixture);
		manager.RequestChangeScene(SceneName::DebugScene); manager.ApplyPendingChanges();
		std::filesystem::current_path(projectDir);
		Scene* scene = manager.GetCurrentScene(); Require(scene != nullptr, "Fixture scene");
		TestRuntime(scene); TestRendering(scene); TestAssets(scene);
		manager.Uninit();
		std::cout << "PASS: frames/UV/loop, projected billboard/anchor, ignition, flicker/light, edit/pause, item/stow, transparent routing, strict shader, GPU visibility/occlusion/state, prefab and scene hierarchies\n";
		return 0;
	}
	catch (const std::exception& error)
	{
		std::filesystem::current_path(projectDir);
		std::cerr << "FAIL: " << error.what() << '\n';
		return 1;
	}
}
