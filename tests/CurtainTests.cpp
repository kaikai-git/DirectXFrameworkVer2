#include "Component/Environment/CurtainRenderer.h"
#include "Asset/AssetRegistry.h"
#include "ComponentFactory.h"
#include "GameObject.h"
#include "Light/LightManager.h"
#include "LightComponent.h"
#include "Physics/ClothSimulation.h"
#include "Renderer.h"
#include "SceneManager.h"
#include "Shadow/ShadowRenderer.h"
#include "Environment/WindowGlassRenderer.h"
#include "Transform.h"
#include <ScreenGrab.h>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>
#include <wincodec.h>
#pragma comment(lib, "windowscodecs.lib")

using namespace DirectX::SimpleMath;
using Microsoft::WRL::ComPtr;
using Cloth = ClothSimulation;

namespace
{
	/** @brief 条件不成立で検証を止める @param condition 成功条件 @param message 失敗の説明 */
	void Require(bool condition, const std::string& message)
	{
		if (!condition) throw std::runtime_error(message);
	}

	/**
	 * @brief 面の角ごとに頂点が分かれたモデルと同じく、同じ位置を重複させた格子の頂点を作る
	 * @param rows 段数 @param columns 列数
	 * @return 上端をy=0として下へ並ぶ頂点の位置
	 */
	std::vector<Vector3> MakeGrid(int rows, int columns)
	{
		std::vector<Vector3> positions;
		for (int row = 0; row < rows; ++row)
		{
			for (int column = 0; column < columns; ++column)
			{
				const Vector3 position(static_cast<float>(column), -static_cast<float>(row), 0.0f);
				positions.push_back(position);
				positions.push_back(position);
			}
		}
		return positions;
	}

	/** @brief 検証用の7段×9列の布を作る @param cloth 構築先 */
	void BuildCloth(Cloth& cloth)
	{
		std::vector<int> mapping;
		Require(cloth.Build(MakeGrid(7, 9), mapping), "Cloth build");
	}

	/** @brief 指定の秒数だけ一定のフレーム間隔で計算を進める */
	void Run(Cloth& cloth, const Cloth::Settings& settings, float seconds, float frame = 1.0f / 60.0f)
	{
		for (float time = 0.0f; time < seconds; time += frame) cloth.Step(frame, settings);
	}

	/** @brief 裾の段の奥行きの平均を返す @param cloth 対象の布 @return 平均のZ */
	float HemDepth(const Cloth& cloth)
	{
		float sum = 0.0f;
		for (int column = 0; column < cloth.GetColumnCount(); ++column)
		{
			sum += cloth.GetParticles()[(cloth.GetRowCount() - 1) * cloth.GetColumnCount() + column].position.z;
		}
		return sum / cloth.GetColumnCount();
	}

	/** @brief 頂点の統合、格子の判定、固定する段、バネの本数を検証する */
	void TestBuild()
	{
		Cloth cloth;
		std::vector<int> mapping;
		const auto positions = MakeGrid(7, 9);
		Require(cloth.Build(positions, mapping), "Grid is accepted");
		Require(cloth.GetRowCount() == 7 && cloth.GetColumnCount() == 9 && cloth.GetParticles().size() == 63, "Duplicated vertices are welded");
		Require(mapping.size() == positions.size() && mapping[0] == mapping[1], "Vertices at the same position share a particle");
		for (std::size_t vertex = 0; vertex < positions.size(); ++vertex)
		{
			Require(Vector3::Distance(cloth.GetParticles()[mapping[vertex]].rest, positions[vertex]) < 0.001f, "Mapping keeps positions");
		}
		for (int index = 0; index < 63; ++index)
		{
			Require(cloth.GetParticles()[index].isPinned == (index < 9), "Only the top row is pinned");
		}
		const std::size_t expected = 7 * 8 + 9 * 6 + 2 * 6 * 8 + 7 * 7 + 9 * 5;
		Require(cloth.GetSprings().size() == expected, "Spring count");
		for (const auto& spring : cloth.GetSprings())
		{
			Require(spring.restLength > 0.0f, "Natural length comes from the rest shape");
		}
		Require(Vector3::Distance(cloth.CalculateNormal(30), -Vector3::UnitZ) < 0.001f, "Flat cloth faces -Z");

		auto missing = positions;
		missing.pop_back();
		missing.pop_back();
		Require(!cloth.Build(missing, mapping), "Incomplete grid is rejected");
		Require(!cloth.Build(MakeGrid(1, 5), mapping), "One row is rejected");
		Require(!cloth.Build({}, mapping) && !cloth.IsBuilt(), "Empty input is rejected");
	}

	/** @brief 風が無ければ上端を固定したまま伸びすぎずに落ち着くことを検証する */
	void TestHanging()
	{
		Cloth cloth;
		BuildCloth(cloth);
		Cloth::Settings settings;
		settings.windStrength = 0.0f;
		settings.useWall = false;
		Run(cloth, settings, 8.0f);
		float maximumStretch = 0.0f;
		for (const auto& spring : cloth.GetSprings())
		{
			const float length = Vector3::Distance(cloth.GetParticles()[spring.particleA].position, cloth.GetParticles()[spring.particleB].position);
			maximumStretch = (std::max)(maximumStretch, length / spring.restLength);
		}
		std::cout << "Hanging: maximum stretch=" << maximumStretch << "\n";
		Require(maximumStretch < 1.1f, "Cloth does not stretch much under gravity");
		for (const auto& particle : cloth.GetParticles())
		{
			Require(particle.velocity.Length() < 0.05f, "Cloth comes to rest");
			if (particle.isPinned) Require(particle.position == particle.rest, "Pinned particles stay");
		}
	}

	/** @brief 風の向きへ裾が動き、上端は動かず、向きが無ければ力が掛からないことを検証する */
	void TestWind()
	{
		Cloth::Settings settings;
		settings.gustStrength = 0.0f;
		settings.useWall = false;
		Cloth cloth;
		BuildCloth(cloth);
		Run(cloth, settings, 3.0f);
		std::cout << "Wind: hem depth=" << HemDepth(cloth) << "\n";
		Require(HemDepth(cloth) < -0.5f, "Hem moves with the wind");
		for (int column = 0; column < 9; ++column)
		{
			Require(cloth.GetParticles()[column].position == cloth.GetParticles()[column].rest, "The rail stays fixed");
		}
		settings.windDirection = Vector3::UnitZ;
		cloth.Reset();
		Run(cloth, settings, 3.0f);
		Require(HemDepth(cloth) > 0.5f, "Opposite wind moves the hem the other way");
		settings.windDirection = Vector3::Zero;
		cloth.Reset();
		Run(cloth, settings, 3.0f);
		Require(std::fabs(HemDepth(cloth)) < 0.001f, "Zero direction means no wind");

		// 風の強弱で裾が動き続け、止まった形に収束しない。
		settings = Cloth::Settings{};
		settings.useWall = false;
		cloth.Reset();
		float minimum = (std::numeric_limits<float>::max)(), maximum = (std::numeric_limits<float>::lowest)();
		for (int second = 0; second < 40; ++second)
		{
			Run(cloth, settings, 0.5f);
			minimum = (std::min)(minimum, HemDepth(cloth));
			maximum = (std::max)(maximum, HemDepth(cloth));
		}
		std::cout << "Gusty wind: hem depth range=" << minimum << " to " << maximum << "\n";
		Require(maximum - minimum > 0.3f, "Gusts keep the cloth moving");
	}

	/** @brief 突風の倍率が範囲に収まり、静かな時間と強い時間の両方があることを検証する */
	void TestGust()
	{
		float minimum = 1.0f, maximum = 0.0f;
		for (int step = 0; step < 20000; ++step)
		{
			const float gust = Cloth::CalculateGust(step * 0.01, 0.15f, 1.0f, 0.3f);
			Require(gust >= 0.0f && gust <= 1.0f, "Gust stays in range");
			minimum = (std::min)(minimum, gust);
			maximum = (std::max)(maximum, gust);
		}
		Require(minimum < 0.01f && maximum > 0.9f, "Gust has calm and strong moments");
		Require(Cloth::CalculateGust(12.3, 0.15f, 0.0f, 0.0f) == 1.0f, "Zero strength keeps constant wind");
		Require(std::fabs(Cloth::CalculateGust(12.3, 0.15f, 0.5f, 0.0f) - 1.0f) <= 0.5f, "Partial strength keeps part of the wind");
	}

	/** @brief 壁の向こうへ吹かれても粒子が壁を越えないことを検証する */
	void TestWall()
	{
		Cloth::Settings settings;
		settings.windDirection = Vector3::UnitZ;
		settings.gustStrength = 0.0f;
		settings.wallDistance = 0.2f;
		Cloth cloth;
		BuildCloth(cloth);
		for (int frame = 0; frame < 300; ++frame)
		{
			cloth.Step(1.0f / 60.0f, settings);
			for (const auto& particle : cloth.GetParticles())
			{
				Require(particle.position.z <= 0.2f + 0.0001f, "Particles stay in front of the wall");
			}
		}
		Require(HemDepth(cloth) > 0.15f, "Cloth is pressed against the wall");
	}

	/** @brief 最も硬い設定や異常な経過時間でも発散しないことを検証する */
	void TestStability()
	{
		Cloth::Settings hard;
		hard.stiffness = 3000.0f;
		hard.bendStiffness = 1000.0f;
		hard.mass = 0.5f;
		hard.windStrength = 100.0f;
		hard.turbulence = 1.0f;
		hard.useWall = false;
		Require(Cloth::CalculateTimeStep(hard) < Cloth::CalculateTimeStep(Cloth::Settings{}), "Stiffer cloth uses a smaller step");
		Require(Cloth::CalculateTimeStep(Cloth::Settings{}) <= 1.0f / 120.0f, "Default step");

		Cloth cloth;
		BuildCloth(cloth);
		const float frames[] = { 1.0f / 60.0f, 0.5f, 1.0f / 240.0f, 5.0f, std::numeric_limits<float>::quiet_NaN(),
			-1.0f, std::numeric_limits<float>::infinity(), 0.0f };
		float farthest = 0.0f;
		for (int frame = 0; frame < 2000; ++frame)
		{
			cloth.Step(frames[frame % 8], hard);
			for (const auto& particle : cloth.GetParticles())
			{
				Require(std::isfinite(particle.position.x) && std::isfinite(particle.position.y) && std::isfinite(particle.position.z), "Positions stay finite");
				farthest = (std::max)(farthest, Vector3::Distance(particle.position, particle.rest));
			}
		}
		std::cout << "Stability: farthest from rest=" << farthest << "\n";
		// 高さ6の布なので、発散していなければ布の大きさ程度の範囲に収まる。
		Require(farthest < 20.0f, "Hard settings do not explode");
		// 爆発していれば復帰処理でモデルの形へ戻るが、それに頼らず収まっていることも確かめる。
		Require(farthest > 0.1f, "Hard settings still move the cloth");
	}

	/** @brief フレームレートが違っても固定の刻みで同じ動きになり、Resetで元へ戻ることを検証する */
	void TestFrameRateAndReset()
	{
		Cloth::Settings settings;
		settings.useWall = false;
		Cloth slow, fast;
		BuildCloth(slow);
		BuildCloth(fast);
		Run(slow, settings, 4.0f, 1.0f / 30.0f);
		Run(fast, settings, 4.0f, 1.0f / 240.0f);
		std::cout << "Frame rate: hem difference=" << std::fabs(HemDepth(slow) - HemDepth(fast)) << "\n";
		Require(std::fabs(HemDepth(slow) - HemDepth(fast)) < 0.1f, "Motion does not depend on the frame rate");

		slow.Reset();
		for (const auto& particle : slow.GetParticles())
		{
			Require(particle.position == particle.rest && particle.velocity == Vector3::Zero, "Reset restores the rest shape");
		}

		// 開始時に垂らしておくと、最初のフレームで大きく落ちない。
		settings.windStrength = 0.0f;
		slow.Settle(settings, 3.0f);
		const Vector3 settled = slow.GetParticles()[60].position;
		slow.Step(1.0f / 60.0f, settings);
		Require(Vector3::Distance(settled, slow.GetParticles()[60].position) < 0.02f, "Settled cloth does not jump");
		Require(settled.y < slow.GetParticles()[60].rest.y, "Settling lets the cloth hang");
	}

	/** @brief 実際のカーテンのモデルで粒子と表裏の頂点が作られ、設定が保存されることを検証する */
	void TestRealCurtain(Scene* scene)
	{
		GameObject* object = GameObject::Instantiate("Curtain");
		auto* curtain = object->AddComponent<CurtainRenderer>();
		scene->UpdateEditor(0.0f);
		const Cloth& cloth = curtain->GetSimulation();
		Require(cloth.GetRowCount() == 7 && cloth.GetColumnCount() == 9 && cloth.GetParticles().size() == 63, "Curtain model becomes a 7 by 9 grid");
		const auto& vertices = curtain->GetDrawVertices();
		std::cout << "Curtain: particles=" << cloth.GetParticles().size() << " springs=" << cloth.GetSprings().size()
			<< " draw vertices=" << vertices.size() << " draw indices=" << curtain->GetDrawIndexCount() << "\n";
		Require(vertices.size() == 384, "Vertices are doubled for the back side");
		Require(curtain->GetDrawIndexCount() == 576, "Triangles are doubled for the back side");
		for (std::size_t vertex = 0; vertex < 192; ++vertex)
		{
			// 裏面は影で自分自身を遮らないよう、薄い厚みの分だけ離れている。
			Require(Vector3::Distance(vertices[vertex].position, vertices[192 + vertex].position) < 0.05f, "Both sides stay together");
			Require(Vector3::Distance(vertices[vertex].normal, -vertices[192 + vertex].normal) < 0.0001f, "Back side normal is flipped");
		}

		// Editのプレビューで揺れ、止めるとモデルの形へ戻る。
		const Vector3 restHem = cloth.GetParticles()[58].rest;
		for (int frame = 0; frame < 120; ++frame) scene->UpdateEditor(1.0f / 60.0f);
		Require(Vector3::Distance(cloth.GetParticles()[58].position, restHem) > 0.05f, "Preview moves the cloth");
		Require(vertices[0].position.y <= 0.001f, "Draw vertices follow the simulation");
		nlohmann::json settings = curtain->SaveComponent();
		settings["PreviewInEditor"] = false;
		curtain->LoadComponent(settings);
		scene->UpdateEditor(1.0f / 60.0f);
		Require(cloth.GetParticles()[58].position == restHem, "Stopping the preview restores the rest shape");

		// Playでは垂れた状態から始まり、時間とともに動く。
		curtain->StartRuntime();
		const Vector3 started = cloth.GetParticles()[58].position;
		Require(started.y < restHem.y, "Play starts with the cloth hanging");
		for (int frame = 0; frame < 120; ++frame) curtain->UpdateRuntime(1.0f / 60.0f);
		Require(Vector3::Distance(cloth.GetParticles()[58].position, started) > 0.05f, "Play moves the cloth");

		// 保存と復元。
		settings = curtain->SaveComponent();
		settings["Stiffness"] = 800.0f;
		settings["WindStrength"] = 22.0f;
		settings["WindDirection"] = { {"x", 0.5f}, {"y", 0.0f}, {"z", -1.0f} };
		settings["UseWall"] = false;
		settings["WallDistance"] = 1.5f;
		settings["CastShadow"] = false;
		curtain->LoadComponent(settings);
		const nlohmann::json saved = curtain->SaveComponent();
		Require(saved.at("ModelKey") == "GEO_Curtain_001", "Model key");
		Require(saved.at("Stiffness") == 800.0f && saved.at("WindStrength") == 22.0f && saved.at("WallDistance") == 1.5f, "Float properties");
		Require(saved.at("UseWall") == false && saved.at("CastShadow") == false, "Bool properties");
		Require(saved.at("WindDirection") == settings["WindDirection"], "Vector property");
		GameObject restored;
		auto* copy = restored.AddComponent<CurtainRenderer>();
		copy->LoadComponent(saved);
		Require(copy->SaveComponent() == saved, "Roundtrip");

		// 存在しないモデルでも落ちず、描かない。
		settings["ModelKey"] = "NoSuchCurtainModel";
		curtain->LoadComponent(settings);
		scene->UpdateEditor(1.0f / 60.0f);
		Require(curtain->GetDrawVertices().empty(), "Missing model is not drawn");

		object->Destroy();
		scene->UpdateEditor(0.0f);
	}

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

	/** @brief 描画結果を0から1の明るさの配列として読み戻す @param source 読み戻すテクスチャ @return 画素ごとの明るさ */
	std::vector<float> ReadBrightness(ID3D11Texture2D* source)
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
		std::vector<float> brightness(static_cast<std::size_t>(desc.Width) * desc.Height);
		for (UINT y = 0; y < desc.Height; ++y)
		{
			const auto* row = static_cast<const std::uint8_t*>(mapped.pData) + static_cast<std::size_t>(y) * mapped.RowPitch;
			for (UINT x = 0; x < desc.Width; ++x)
			{
				brightness[static_cast<std::size_t>(y) * desc.Width + x] = (row[x * 4] + row[x * 4 + 1] + row[x * 4 + 2]) / (3.0f * 255.0f);
			}
		}
		context->Unmap(staging.Get(), 0);
		return brightness;
	}

	/** @brief 表からも裏からも布が見え、裏面が裏側のライトで照らされることを実際の画素で検証する */
	void TestTwoSided(Scene* scene)
	{
		constexpr int Size = 128;
		HWND window = CreateWindowExW(0, L"STATIC", L"Curtain test", WS_OVERLAPPEDWINDOW, 0, 0, Size, Size, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
		Require(window != nullptr, "Hidden window");
		Renderer renderer;
		Require(SUCCEEDED(renderer.InitWindow(Size, Size, window)), "Window renderer");
		GameObject* object = GameObject::Instantiate("TwoSidedCurtain");
		auto* curtain = object->AddComponent<CurtainRenderer>();
		nlohmann::json settings = curtain->SaveComponent();
		settings["PreviewInEditor"] = false;
		curtain->LoadComponent(settings);
		scene->UpdateEditor(0.0f);

		Matrix projection = DirectX::XMMatrixPerspectiveFovLH(DirectX::XMConvertToRadians(60.0f), 1.0f, 0.1f, 100.0f);
		/** @brief 指定の位置から布の中央を見て、中心の明るさを返す */
		const auto centerBrightness = [&](float cameraZ, float lightZ)
		{
			Matrix view = DirectX::XMMatrixLookAtLH(Vector3(0.0f, -3.0f, cameraZ), Vector3(0.0f, -3.0f, 0.0f), Vector3::UnitY);
			LightConstantBuffer lights{};
			lights.ambientColor = Vector3::Zero;
			lights.ambientIntensity = 0.0f;
			lights.lightCount = 1;
			lights.lights[0].type = LightType::PointLight;
			lights.lights[0].position = Vector3(0.0f, -3.0f, lightZ);
			lights.lights[0].range = 50.0f;
			lights.lights[0].intensity = 5.0f;
			renderer.BeginScenePass();
			renderer.SetViewMatrix(&view);
			renderer.SetProjectionMatrix(&projection);
			renderer.SetLightData(lights);
			curtain->Draw(&renderer);
			const auto brightness = ReadBrightness(GetBoundTarget().Get());
			return brightness[static_cast<std::size_t>(Size / 2) * Size + Size / 2];
		};
		// 背景の塗りつぶしは0.1なので、それより明るければ布が描かれている。
		const float frontLit = centerBrightness(-8.0f, -6.0f);
		const float backLit = centerBrightness(8.0f, 6.0f);
		const float backDark = centerBrightness(8.0f, -6.0f);
		std::cout << "Two sided: front lit=" << frontLit << " back lit=" << backLit << " back with light behind=" << backDark << "\n";
		Require(frontLit > 0.12f, "Front side is visible and lit");
		Require(backLit > 0.12f, "Back side is visible and lit");
		Require(backDark < backLit, "Back side normal faces away from the front");

		object->Destroy();
		scene->UpdateEditor(0.0f);
		renderer.UninitWindow();
		DestroyWindow(window);
	}

	/**
	 * @brief 実際のAlphaSceneのキッチンの窓の両側に吊り、揺れと影を画像と画素で検証する
	 * @param outputDir 確認用の画像の保存先
	 */
	void TestAlphaScene(const std::filesystem::path& outputDir)
	{
		auto& manager = SceneManager::GetInstance();
		manager.RequestChangeScene(SceneName::Alpha);
		manager.ApplyPendingChanges();
		Scene* scene = manager.GetCurrentScene();
		Require(scene != nullptr, "AlphaScene");
		// シーン側に設定済みのカーテンがあっても、同じ条件で比較できるよう先にテストの布だけを動かす。
		std::vector<CurtainRenderer*> savedCurtains;
		for (GameObject* object : scene->GetRawCurrentSceneGameObjects())
		{
			if (auto* existing = object->GetComponent<CurtainRenderer>())
			{
				existing->SetEnabled(false);
				savedCurtains.push_back(existing);
			}
		}

		constexpr int Width = 960, Height = 540;
		HWND window = CreateWindowExW(0, L"STATIC", L"Curtain scene test", WS_OVERLAPPEDWINDOW, 0, 0, Width, Height, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
		Require(window != nullptr, "Hidden window");
		Renderer renderer;
		Require(SUCCEEDED(renderer.InitWindow(Width, Height, window)), "Window renderer");

		// 窓の両側の廊下側へ吊る。壁の廊下側の面はz=121.3で、布の中心からの距離をモデルの単位へ直して壁とする。
		/** @brief テスト用のカーテンを1枚置く */
		const auto addCurtain = [&](const char* name, float x)
		{
			GameObject* object = GameObject::Instantiate(name);
			object->GetTransform()->SetLocalPosition(x, 25.5f, 120.0f);
			object->GetTransform()->SetLocalScale(5.3f, 5.3f, 5.3f);
			auto* curtain = object->AddComponent<CurtainRenderer>();
			nlohmann::json settings = curtain->SaveComponent();
			settings["WallDistance"] = 0.245f;
			curtain->LoadComponent(settings);
			return curtain;
		};
		auto* left = addCurtain("TestCurtainLeft", 71.7f);
		auto* right = addCurtain("TestCurtainRight", 95.5f);

		// 布の揺れと影が見えるよう、廊下を照らすライトを置く。
		GameObject* lightObject = GameObject::Instantiate("TestHallLight");
		lightObject->GetTransform()->SetLocalPosition(83.6f, 24.0f, 104.0f);
		auto* light = lightObject->AddComponent<LightComponent>();
		nlohmann::json lightSettings = light->SaveComponent();
		lightSettings["Range"] = 70.0f;
		lightSettings["Intensity"] = 3.0f;
		light->LoadComponent(lightSettings);

		Matrix view = DirectX::XMMatrixLookAtLH(Vector3(83.6f, 13.6f, 92.0f), Vector3(83.6f, 9.0f, 122.0f), Vector3::UnitY);
		Matrix projection = DirectX::XMMatrixPerspectiveFovLH(DirectX::XMConvertToRadians(60.0f), static_cast<float>(Width) / Height, 0.1f, 1000.0f);

		/** @brief 本番のパス順で1フレーム描き、画像へ保存して明るさを読み戻す */
		const auto capture = [&](const wchar_t* fileName)
		{
			ShadowFrameData shadowFrame{};
			ShadowRenderer* shadows = Renderer::GetShadowRenderer();
			const LightConstantBuffer lights = LightManager::GetInstance().BuildLightBuffer(&shadowFrame, shadows->GetSpotLimit(), shadows->GetPointLimit());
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
			Require(SUCCEEDED(DirectX::SaveWICTextureToFile(Renderer::GetDeviceContext(), target.Get(), GUID_ContainerFormatPng, (outputDir / fileName).c_str())), "Save image");
			return ReadBrightness(target.Get());
		};
		/** @brief 2枚の画像の明るさの差の合計を返す */
		const auto difference = [](const std::vector<float>& a, const std::vector<float>& b)
		{
			float sum = 0.0f;
			for (std::size_t index = 0; index < a.size(); ++index) sum += std::fabs(a[index] - b[index]);
			return sum;
		};

		scene->UpdateEditor(0.0f);
		left->StartRuntime();
		right->StartRuntime();
		const auto hanging = capture(L"curtain_0_hanging.png");
		/** @brief 指定の秒数だけ時間を進める */
		const auto advance = [&](float seconds)
		{
			for (float time = 0.0f; time < seconds; time += 1.0f / 60.0f)
			{
				left->UpdateRuntime(1.0f / 60.0f);
				right->UpdateRuntime(1.0f / 60.0f);
			}
		};
		// 突風の周期はおよそ数秒なので、間隔を空けて複数の瞬間を残す。
		advance(1.5f);
		const auto first = capture(L"curtain_1.png");
		advance(1.5f);
		const auto second = capture(L"curtain_2.png");
		advance(1.5f);
		const auto third = capture(L"curtain_3.png");
		advance(1.5f);
		capture(L"curtain_4.png");
		std::cout << "AlphaScene curtains: frame difference=" << difference(hanging, first) << ", " << difference(first, second) << ", " << difference(second, third) << "\n";
		Require(difference(hanging, first) > 10.0f, "Curtains move in the scene");
		Require(difference(first, second) + difference(second, third) > 10.0f, "Curtains keep moving");

		// 2枚の位相がずれて、同じ動きにならない。
		const float leftDepth = left->GetSimulation().GetParticles()[58].position.z;
		const float rightDepth = right->GetSimulation().GetParticles()[58].position.z;
		std::cout << "AlphaScene curtains: hem depth left=" << leftDepth << " right=" << rightDepth << "\n";
		Require(std::fabs(leftDepth - rightDepth) > 0.0001f, "Curtains do not move in sync");

		// 壁を越えていない。
		for (const auto* curtain : { left, right })
		{
			for (const auto& particle : curtain->GetSimulation().GetParticles())
			{
				Require(particle.position.z <= 0.245f + 0.0001f, "Curtains stay in front of the wall");
			}
		}

		// シーンに保存されたカーテンが読み込めて、保存された照明のままで揺れることを確かめる。
		left->SetEnabled(false);
		right->SetEnabled(false);
		for (CurtainRenderer* saved : savedCurtains)
		{
			saved->SetEnabled(true);
			saved->StartRuntime();
			Require(saved->GetSimulation().GetParticles().size() == 63, "Saved curtain builds its cloth");
		}
		if (!savedCurtains.empty())
		{
			const Vector3 started = savedCurtains.front()->GetSimulation().GetParticles()[58].position;
			/** @brief 保存されたカーテンの時間だけを進める */
			const auto advanceSaved = [&](float seconds)
			{
				for (float time = 0.0f; time < seconds; time += 1.0f / 60.0f)
				{
					for (CurtainRenderer* saved : savedCurtains) saved->UpdateRuntime(1.0f / 60.0f);
				}
			};
			advanceSaved(3.0f);
			capture(L"saved_scene_curtains_lit.png");
			lightObject->SetActive(false);
			capture(L"saved_scene_curtains.png");
			advanceSaved(1.5f);
			capture(L"saved_scene_curtains_later.png");
			const Vector3 moved = savedCurtains.front()->GetSimulation().GetParticles()[58].position;
			std::cout << "Saved curtains: count=" << savedCurtains.size() << " hem moved=" << Vector3::Distance(started, moved) << "\n";
			Require(Vector3::Distance(started, moved) > 0.01f, "Saved curtains move");

			// 窓用スポットの光を遮る影が、廊下の壁にも落ちている様子を画像に残す。
			view = DirectX::XMMatrixLookAtLH(Vector3(83.6f, 13.6f, 117.0f), Vector3(83.6f, 8.0f, 90.5f), Vector3::UnitY);
			capture(L"saved_scene_curtains_wall.png");
		}

		renderer.UninitWindow();
		DestroyWindow(window);
	}
}

/**
 * @brief 布の計算・カーテンのコンポーネント・実シーンでの見え方を検証する
 * @return すべて成功した場合は0、それ以外は1
 */
int main()
{
	const auto projectDir = std::filesystem::current_path();
	auto& manager = SceneManager::GetInstance();
	try
	{
		Require(SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)), "COM initialization");
		TestBuild();
		TestHanging();
		TestWind();
		TestGust();
		TestWall();
		TestStability();
		TestFrameRateAndReset();

		Require(SUCCEEDED(Renderer::InitDevice()), "D3D initialization");
		ComponentFactory::RegisterComponents();
		AssetRegistry::GetInstance().Init(projectDir / "assets");
		// 本番シーンの敵や演出を起動しないよう、シーンJSONの無い場所で空のシーンを開く。
		const auto outputDir = projectDir.parent_path() / "x64/CurtainTests";
		const auto fixture = outputDir / "fixture";
		std::filesystem::create_directories(fixture);
		std::filesystem::current_path(fixture);
		manager.RequestChangeScene(SceneName::DebugScene);
		manager.ApplyPendingChanges();
		std::filesystem::current_path(projectDir);
		Scene* scene = manager.GetCurrentScene();
		Require(scene != nullptr, "Fixture scene");
		TestRealCurtain(scene);
		TestTwoSided(scene);
		TestAlphaScene(outputDir);
		manager.Uninit();
		std::cout << "PASS: grid build, hanging, wind, gust, wall, stability, frame rate, real curtain model, serialization, two sided drawing, AlphaScene motion\n";
		return 0;
	}
	catch (const std::exception& error)
	{
		std::filesystem::current_path(projectDir);
		std::cerr << "FAIL: " << error.what() << '\n';
		return 1;
	}
}
