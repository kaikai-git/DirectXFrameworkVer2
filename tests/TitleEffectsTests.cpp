#include "CameraComponent.h"
#include "Component/Animation/Animator.h"
#include "Component/Common/ParticleEmitter.h"
#include "Component/Common/SkeletalMeshRenderer.h"
#include "Component/Environment/CurtainRenderer.h"
#include "Component/Environment/GravityDropEmitter.h"
#include "Component/Environment/RippleSurface.h"
#include "ComponentFactory.h"
#include "GameObject.h"
#include "RenderTestSupport.h"
#include "RuntimeTestSupport.h"
#include "Scene.h"
#include "ScreenGrab.h"
#include "System/Asset/AssetRegistry.h"
#include "Transform.h"
#include <chrono>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <vector>
#include <wincodec.h>

using namespace DirectX::SimpleMath;

/** @brief タイトルの着水と演出を、保存済みシーンと本番の描画資源で検証する処理をまとめる */
namespace
{
	constexpr int Width = 1920;
	constexpr int Height = 1080;

	/**
	 * @brief タイトルのゲームカメラから、影からUIまで描いてピクセルを読み戻す
	 * @param renderer 描画先
	 * @param scene タイトルシーン
	 * @param camera タイトルのゲームカメラ
	 * @param imagePath 指定した場合にPNGを出力するパス
	 * @return ポストプロセス前のシーンカラーのRGBチャンネル
	 * @details
	 * - ゲームカメラの行列を取得してワールドを描き、比較に使うRGBを読み出す
	 * - PNGが必要な場合はポストプロセスとUIを描いた完成画面を保存する
	 */
	std::vector<std::uint8_t> Capture(Renderer& renderer, Scene& scene, CameraComponent& camera, const std::filesystem::path& imagePath = {})
	{
		camera.SetCamera(&renderer);
		Matrix view = renderer.GetViewMatrix();
		Matrix projection = renderer.GetProjectionMatrix();
		RenderScenePasses(renderer, &scene, view, projection);
		const auto target = GetBoundTarget();

		std::vector<std::uint8_t> pixels;
		pixels.reserve(Width * Height * 3);
		ForEachReadbackRow(target.Get(), [&](UINT, const std::uint8_t* row)
		{
			// 影の比較には色だけを使い、描画先に残るアルファ値は集計から外す。
			for (int x = 0; x < Width; ++x)
			{
				pixels.insert(pixels.end(), row + x * 4, row + x * 4 + 3);
			}
		});
		if (!imagePath.empty())
		{
			// VHSのノイズはフレームごとに変わるため、影や波紋の差分に含めない。
			renderer.ApplyPostProcess(true);
			renderer.BeginUIPass();
			scene.DrawUI(&renderer);
			const auto composed = GetBoundTarget();
			Require(SUCCEEDED(DirectX::SaveWICTextureToFile(Renderer::GetDeviceContext(), composed.Get(),
				GUID_ContainerFormatPng, imagePath.c_str())), "Save title capture");
		}
		return pixels;
	}

	/**
	 * @brief RGBの差が目視で判別できるピクセル数を求める
	 * @param first 比較元のRGB
	 * @param second 比較先のRGB
	 * @return いずれかのチャンネルが8以上異なるピクセル数
	 */
	std::size_t CountChangedPixels(const std::vector<std::uint8_t>& first, const std::vector<std::uint8_t>& second)
	{
		Require(first.size() == second.size(), "Capture sizes");
		std::size_t count = 0;
		for (std::size_t index = 0; index < first.size(); index += 3)
		{
			if (std::abs(first[index] - second[index]) >= 8 ||
				std::abs(first[index + 1] - second[index + 1]) >= 8 ||
				std::abs(first[index + 2] - second[index + 2]) >= 8)
			{
				++count;
			}
		}
		return count;
	}

	/**
	 * @brief 滴と飛沫を同じ経過時間だけ更新し、着水がフレームレートによって変わらないか調べる
	 * @param scene タイトルシーン
	 * @param fps 更新回数（1秒あたり）
	 * @details
	 * - 液面と滴の状態をリセットしてから3秒間進める
	 * - 着水による波紋の登録と、生きている飛沫の数を確認する
	 */
	void TestImpact(Scene& scene, int fps)
	{
		auto* pool = scene.FindGameObject("BloodPool");
		auto* surface = pool->GetComponent<RippleSurface>();
		auto* splash = pool->GetComponent<ParticleEmitter>();
		auto* drop = scene.FindGameObject("BloodDrip")->GetComponent<GravityDropEmitter>();
		surface->StartRuntime();
		splash->StartRuntime();
		drop->StartRuntime();
		bool sawSplash = false;
		for (int frame = 0; frame < fps * 3; ++frame)
		{
			StepRuntime(scene, 1.0f / fps);
			const auto count = splash->GetParticleSystem().GetParticles().size();
			sawSplash = sawSplash || count > 0;
			Require(count <= 64, "Splash budget");
		}
		Require(sawSplash && surface->GetActiveRippleCount() == 4, "Repeated impacts produce overlapping ripples and splash");
		Require(!surface->AddImpact(pool->GetTransform()->GetWorldPosition() + Vector3(50.0f, 0.05f, 0.0f)), "Reject exterior hit");
		std::cout << fps << " Hz: " << surface->GetActiveRippleCount() << " active ripples\n";
	}

	/**
	 * @brief 1920×1080のタイトルの更新と描画にかかる時間を計測する
	 * @param renderer 描画先
	 * @param scene タイトルシーン
	 * @details
	 * - 初回描画を済ませ、固定カメラの行列で60フレームを描く
	 * - 計測区間の最後にGPUの描画完了を待ち、Presentを含まない平均時間を出力する
	 */
	void MeasureTitle(Renderer& renderer, Scene& scene)
	{
		D3D11_QUERY_DESC desc{ D3D11_QUERY_EVENT, 0 };
		Microsoft::WRL::ComPtr<ID3D11Query> complete;
		Require(SUCCEEDED(Renderer::GetDevice()->CreateQuery(&desc, complete.GetAddressOf())), "Create draw completion query");
		auto* context = Renderer::GetDeviceContext();
		Matrix view = renderer.GetViewMatrix();
		Matrix projection = renderer.GetProjectionMatrix();
		const auto start = std::chrono::steady_clock::now();
		constexpr int Frames = 60;
		for (int frame = 0; frame < Frames; ++frame)
		{
			StepRuntime(scene, 1.0f / 60.0f);
			RenderScenePasses(renderer, &scene, view, projection);
			renderer.ApplyPostProcess(true);
			renderer.BeginUIPass();
			scene.DrawUI(&renderer);
		}
		context->End(complete.Get());
		context->Flush();
		HRESULT result = S_FALSE;
		// GPU待ち中にCPUを使い続けず、デバイスエラーやタイムアウトも検出する。
		while (result == S_FALSE && std::chrono::steady_clock::now() - start < std::chrono::seconds(10))
		{
			result = context->GetData(complete.Get(), nullptr, 0, D3D11_ASYNC_GETDATA_DONOTFLUSH);
			if (result == S_FALSE) Sleep(1);
		}
		Require(result == S_OK, "Render timing completed");
		const double elapsedMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
		std::cout << "Title 1920x1080 update and render, no Present: " << elapsedMs / Frames << " ms/frame\n";
	}
}

/**
 * @brief 保存済みタイトルで着水、カーテンの揺れ、敵の影、画角を検証する
 * @return 成功時は0、失敗時は1
 * @details
 * - タイトルを開き、異なる更新間隔で着水とパーティクルの上限を確認する
 * - タイトルを撮影し、敵本体の有無と影の有無で描画結果を比較する
 * - 待機アニメーションと着水の後を撮影する
 */
int main()
{
	auto& manager = SceneManager::GetInstance();
	try
	{
		Require(SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)), "COM initialization");
		Require(SUCCEEDED(Renderer::InitDevice()), "D3D initialization");
		ComponentFactory::RegisterComponents();
		AssetRegistry::GetInstance().Init(std::filesystem::current_path() / "assets");
		manager.RequestChangeScene(SceneName::Title);
		manager.ApplyPendingChanges();
		if (manager.IsEditMode())
		{
			manager.RequestEnterPlayMode();
			manager.ApplyPendingChanges();
		}
		Scene* scene = manager.GetCurrentScene();
		Require(scene != nullptr && scene->FindGameObject("BloodPool"), "Title scene");
		scene->StartRuntime();
		for (int fps : { 30, 60, 120 }) TestImpact(*scene, fps);
		auto* pool = scene->FindGameObject("BloodPool");
		auto* surface = pool->GetComponent<RippleSurface>();
		auto* splash = pool->GetComponent<ParticleEmitter>();
		const auto rippleCount = surface->GetActiveRippleCount();
		const auto splashCount = splash->GetParticleSystem().GetParticles().size();
		manager.RequestPausePlayMode();
		manager.ApplyPendingChanges();
		Require(!manager.IsSimulationRunning(), "Editor Pause stops title updates");
		scene->UpdateEditor(0.2f);
		Require(surface->GetActiveRippleCount() == rippleCount &&
			splash->GetParticleSystem().GetParticles().size() == splashCount, "Pause preserves the effects in flight");
		manager.RequestResumePlayMode();
		manager.ApplyPendingChanges();
		Require(manager.IsSimulationRunning(), "Editor resumes title updates");

		HWND window = CreateWindowExW(0, L"STATIC", L"Title Effects Test", WS_OVERLAPPEDWINDOW,
			0, 0, Width, Height, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
		Require(window != nullptr, "Hidden window");
		Renderer renderer;
		Require(SUCCEEDED(renderer.InitWindow(Width, Height, window)), "Window renderer");

		auto* camera = scene->FindGameObject("Camera0")->GetComponent<CameraComponent>();
		auto* warden = scene->FindGameObject("TitleWarden");
		auto* skeletal = warden->GetComponent<SkeletalMeshRenderer>();
		auto* curtain = scene->FindGameObject("TitleCurtain")->GetComponent<CurtainRenderer>();
		const auto output = std::filesystem::current_path().parent_path() / "x64/TitleEffectsTests";
		std::filesystem::create_directories(output);
		// 着水直後の外向きの波が液面に残っているフレームで比較する。
		for (int frame = 0; frame < 13; ++frame) StepRuntime(*scene, 1.0f / 60.0f);
		const auto normal = Capture(renderer, *scene, *camera, output / "title.png");
		const auto* shadows = Renderer::GetShadowRenderer();
		Require(shadows->GetPassCount() == 1, "One spotlight shadow pass");
		renderer.GetViewFilter().Hide(warden);
		const auto hidden = Capture(renderer, *scene, *camera);
		renderer.GetViewFilter().Clear();
		skeletal->SetEnabled(false);
		const auto noShadow = Capture(renderer, *scene, *camera, output / "title_without_warden.png");
		skeletal->SetEnabled(true);

		const std::size_t bodyPixels = CountChangedPixels(normal, hidden);
		const std::size_t shadowPixels = CountChangedPixels(hidden, noShadow);
		const auto settings = surface->SaveComponent();
		auto stillSettings = settings;
		stillSettings["Amplitude"] = 0.0f;
		surface->LoadComponent(stillSettings);
		const auto stillSurface = Capture(renderer, *scene, *camera);
		surface->LoadComponent(settings);
		const std::size_t ripplePixels = CountChangedPixels(normal, stillSurface);
		std::cout << "Visible body pixels: " << bodyPixels << ", shadow pixels: " << shadowPixels
			<< ", ripple highlight pixels: " << ripplePixels << '\n';

		const auto hem = curtain->GetSimulation().GetParticles().back().position;
		auto* animator = warden->GetComponent<Animator>();
		const float before = animator->GetAnimationTime();
		for (int frame = 0; frame < 18; ++frame)
		{
			StepRuntime(*scene, 1.0f / 60.0f);
		}
		Capture(renderer, *scene, *camera, output / "title_later.png");
		Require(Vector3::Distance(hem, curtain->GetSimulation().GetParticles().back().position) > 0.001f, "Curtain moves");
		Require(animator->GetAnimationTime() != before, "Warden idle playback");
		Require(ripplePixels > 100, "Ripples visibly change liquid lighting");
		Require(bodyPixels == 0 && shadowPixels > 200, "Shadow is visible and the Warden stays out of view");
		MeasureTitle(renderer, *scene);
		manager.Uninit();
		renderer.UninitWindow();
		DestroyWindow(window);
		std::cout << "PASS: repeated impacts, overlapping ripples, splash budget, curtain motion, off-screen animated shadow\n";
		return 0;
	}
	catch (const std::exception& error)
	{
		std::cerr << "FAIL: " << error.what() << '\n';
		manager.Uninit();
		return 1;
	}
}
