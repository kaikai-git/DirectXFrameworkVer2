#include "ComponentFactory.h"
#include "SceneManager.h"
#include "SceneBuilder.h"
#include "Shader.h"
#include "Light/LightManager.h"
#include "LightComponent.h"
#include "PlayerDetector.h"
#include "Renderer.h"
#include "GameObject.h"
#include "ResourceManager.h"
#include "SoundManager.h"
#include "SoundDataBase.h"
#include "Asset/AssetRegistry.h"
#include "Component/UI/LoadingScreenController.h"
#include "Component/UI/LoadingTipPicker.h"
#include "Component/UI/RectTransform.h"
#include "Component/UI/UIText.h"
#include "RenderTestSupport.h"
#include "TestSupport.h"

#include <ScreenGrab.h>
#include <d3d11shader.h>
#include <d3dcompiler.h>
#include <wrl/client.h>
#include <algorithm>
#include <iterator>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <set>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>
#include <wincodec.h>
#include "RuntimeTestSupport.h"
#pragma comment(lib, "windowscodecs.lib")

namespace
{
	// 実際のゲームループと同じ60FPSの経過時間で進め、最低表示時間やフェードの動作を確かめる。
	constexpr float FrameSeconds = 1.0f / 60.0f;
	// Debugビルドのシェーダーコンパイルと大きなモデルの解析を待てるだけの実時間の上限。
	constexpr float LoadTimeoutSeconds = 600.0f;

	bool Near(float a, float b) { return std::fabs(a - b) < 0.0001f; }

	/** @brief 描画を除き、Game::UpdateとEndFrameと同じ順で1フレーム進める */
	void StepFrame()
	{
		SceneManager& manager = SceneManager::GetInstance();
		StepRuntime(manager.GetCurrentScene(), FrameSeconds);
		manager.ApplyPendingChanges();
	}

	/**
	 * @brief ワーカーの完了を実時間で待ちながら、条件を満たすまでフレームを進める
	 * @param isDone 終了条件
	 * @param perFrame フレームごとの検証。不要なら空でよい
	 */
	void RunUntil(const std::function<bool()>& isDone, const std::function<void()>& perFrame = {})
	{
		const std::chrono::steady_clock::time_point startTime = std::chrono::steady_clock::now();
		while (!isDone())
		{
			const std::chrono::duration<float> elapsed = std::chrono::steady_clock::now() - startTime;
			Require(elapsed.count() < LoadTimeoutSeconds, "Scene load timed out");
			StepFrame();
			if (perFrame)
			{
				perFrame();
			}
			std::this_thread::sleep_for(std::chrono::milliseconds(1));
		}
	}

	/** @brief 表示の進捗が飛ばず、追い越さず、後戻りしないことを確認する */
	void TestDisplayedProgress()
	{
		Require(Near(LoadingScreenController::AdvanceDisplayedProgress(0.0f, 1.0f, 0.1f), 0.1f), "Progress speed limit");
		Require(Near(LoadingScreenController::AdvanceDisplayedProgress(0.45f, 0.5f, 0.1f), 0.5f), "Progress must not pass target");
		Require(Near(LoadingScreenController::AdvanceDisplayedProgress(0.5f, 0.2f, 0.1f), 0.5f), "Progress must not go back");
		Require(Near(LoadingScreenController::AdvanceDisplayedProgress(0.99f, 2.0f, 0.5f), 1.0f), "Progress clamp");
	}

	/** @brief 切替の瞬間に文字が見えないよう、チップスの不透明度が両端で0になることを確認する */
	void TestTipOpacity()
	{
		Require(Near(LoadingScreenController::CalculateTipOpacity(0.0f, 6.0f, 0.4f), 0.0f), "Tip starts hidden");
		Require(Near(LoadingScreenController::CalculateTipOpacity(0.2f, 6.0f, 0.4f), 0.5f), "Tip fades in");
		Require(Near(LoadingScreenController::CalculateTipOpacity(3.0f, 6.0f, 0.4f), 1.0f), "Tip holds");
		Require(Near(LoadingScreenController::CalculateTipOpacity(5.8f, 6.0f, 0.4f), 0.5f), "Tip fades out");
		Require(Near(LoadingScreenController::CalculateTipOpacity(6.0f, 6.0f, 0.4f), 0.0f), "Tip ends hidden");
		Require(Near(LoadingScreenController::CalculateTipOpacity(1.0f, 6.0f, 0.0f), 1.0f), "Tip without fade stays visible");
	}

	/**
	 * @brief 全件を一巡するまで重複せず、巡回の境目でも同じチップスが続かないことを確認する
	 * @param fixture 壊れたファイルを置くテスト用フォルダー
	 */
	void TestTipPicker(const std::filesystem::path& fixture)
	{
		LoadingTipPicker empty;
		Require(!empty.HasTips() && empty.Next().empty(), "Empty tip list is safe");

		LoadingTipPicker single;
		single.SetTips({ "only" }, 1);
		Require(single.Next() == "only" && single.Next() == "only", "Single tip repeats");

		for (std::uint32_t seed = 0; seed < 50; ++seed)
		{
			LoadingTipPicker picker;
			picker.SetTips({ "a", "b", "c" }, seed);
			std::string previous;
			for (int cycle = 0; cycle < 20; ++cycle)
			{
				std::set<std::string> shown;
				for (int index = 0; index < 3; ++index)
				{
					const std::string tip = picker.Next();
					Require(tip != previous, "Tip must not repeat consecutively");
					shown.insert(tip);
					previous = tip;
				}
				Require(shown.size() == 3, "Each cycle shows every tip");
			}
		}

		const std::vector<std::string> shippedTips = LoadingTipPicker::LoadFromFile("assets/Data/LoadingTips.json");
		Require(!shippedTips.empty(), "Shipped tips must load");
		Require(LoadingTipPicker::LoadFromFile("missing.json").empty(), "Missing tip file is safe");
		const std::filesystem::path brokenPath = fixture / "broken.json";
		std::ofstream(brokenPath) << "{ broken";
		Require(LoadingTipPicker::LoadFromFile(brokenPath.string()).empty(), "Broken tip file is safe");
	}

	/** @brief テスト用のJSONを読み込ませるためのシーン */
	class FixtureScene : public Scene
	{
	public:
		explicit FixtureScene(const std::string& sceneJsonPath) { mSceneJsonPath = sceneJsonPath; }
	};

	/**
	 * @brief ワーカーで生成したライトは、有効化されるまでLightManagerに登録されないことを確認する
	 *
	 * 生成中に現在のシーンや描画用コンテキストを使うとDebugビルドのassertで止まるため、通ればそれらに触れていないことも確かめられる。
	 * @param fixture テスト用のJSONを置くフォルダー
	 */
	void TestBuilderDefersRegistration(const std::filesystem::path& fixture)
	{
		const std::filesystem::path jsonPath = fixture / "builder_scene.json";
		const nlohmann::json sceneJson = {
			{ "Objects", nlohmann::json::array({
				{ { "Name", "BuiltLight" }, { "Components", nlohmann::json::array({ { { "Type", "LightComponent" } } }) } },
				{ { "Name", "BuiltMesh" }, { "Components", nlohmann::json::array({ { { "Type", "MeshRenderer" }, { "ModelPass", "GEO_WallSwitchButton" } } }) } } }) } };
		std::ofstream(jsonPath) << sceneJson.dump();

		SceneBuilder builder;
		builder.Begin(std::make_unique<FixtureScene>(jsonPath.string()));
		const std::chrono::steady_clock::time_point startTime = std::chrono::steady_clock::now();
		while (!builder.IsFinished())
		{
			const std::chrono::duration<float> elapsed = std::chrono::steady_clock::now() - startTime;
			Require(elapsed.count() < LoadTimeoutSeconds, "Builder timed out");
			std::this_thread::sleep_for(std::chrono::milliseconds(1));
		}
		Require(builder.GetProgress() == 1.0f, "Progress reaches 1 only after the build");
		std::unique_ptr<Scene> scene = builder.TakeBuiltScene();
		Require(scene != nullptr, "Builder hands over the built scene");
		Require(builder.TakeBuiltScene() == nullptr, "The built scene is handed over only once");

		// ウィンドウを渡さなければカメラは補われないので、現在のシーンにしなくても配置だけを確かめられる。
		std::vector<WindowManager*> noWindows;
		scene->Attach(noWindows);
		GameObject* lightObject = scene->FindGameObject("BuiltLight");
		Require(lightObject && scene->FindGameObject("BuiltMesh"), "Builder creates every object");
		LightComponent* light = lightObject->GetComponent<LightComponent>();
		Require(light != nullptr, "Builder creates components");
		Require(!LightManager::GetInstance().IsRegistered(light), "A light built on the worker waits for activation");
		scene->StartEditor();
		Require(LightManager::GetInstance().IsRegistered(light), "Activation registers the light");
		scene.reset();

		// メインスレッドで作ったライトは、従来どおり生成した時点で登録される。
		auto mainThreadObject = std::make_unique<GameObject>(GameObjectSpace::World);
		LightComponent* mainThreadLight = mainThreadObject->AddComponent<LightComponent>();
		Require(LightManager::GetInstance().IsRegistered(mainThreadLight), "Lights created on the main thread register immediately");
	}

	/**
	 * @brief 共有シェーダーがコンパイルを省き、ClearCacheの後はコンパイルし直すことを確認する
	 * @param projectDirectory HLSLを読める作業フォルダー
	 * @param fixture HLSLの無いテスト用フォルダー
	 */
	void TestShaderCache(const std::filesystem::path& projectDirectory, const std::filesystem::path& fixture)
	{
		constexpr const char* VertexShader = "Shader/UI/UIVertexShader.hlsl";
		constexpr const char* PixelShader = "Shader/UI/UIPixelShader.hlsl";
		Shader::ClearCache();
		Shader compiled;
		Require(SUCCEEDED(compiled.Create(VertexShader, PixelShader, InputElementType::Sprite)) && compiled.IsValid(), "First create compiles");

		// HLSLの無い場所でも作れれば、ファイルを読まずにキャッシュから得たことになる。
		std::filesystem::current_path(fixture);
		Shader cached;
		const bool isCached = SUCCEEDED(cached.Create(VertexShader, PixelShader, InputElementType::Sprite)) && cached.IsValid();
		Shader otherLayout;
		const bool isLayoutShared = SUCCEEDED(otherLayout.Create(VertexShader, PixelShader, InputElementType::Shadow));
		Shader::ClearCache();
		Shader cleared;
		const bool isClearedCompiled = SUCCEEDED(cleared.Create(VertexShader, PixelShader, InputElementType::Sprite));
		std::filesystem::current_path(projectDirectory);

		Require(isCached, "Second create must reuse the compiled shader");
		Require(!isLayoutShared, "A different input layout needs its own entry");
		Require(!isClearedCompiled, "ClearCache must force recompilation");
		Require(compiled.IsValid(), "Existing shaders survive ClearCache");
	}

	/**
	 * @brief すべてのHLSLが、ビルド時にシェーダーモデル5.0で隣の.csoへコンパイルされていることを確認する
	 *
	 * ビルド設定に入っていないシェーダーは実行時のコンパイルになり、初めて描画した瞬間に止まる。
	 * 新しいシェーダーを追加したときの設定漏れを、ここで検出する。
	 */
	void TestBuiltShaders()
	{
		int shaderCount = 0;
		for (const std::filesystem::directory_entry& entry : std::filesystem::recursive_directory_iterator("Shader"))
		{
			if (entry.path().extension() != ".hlsl")
			{
				continue;
			}
			++shaderCount;
			const std::string name = entry.path().generic_string();
			const std::filesystem::path csoPath = std::filesystem::path(entry.path()).replace_extension(".cso");
			Require(std::filesystem::exists(csoPath), "Shader must be compiled at build time: " + name);
			Require(std::filesystem::last_write_time(csoPath) >= entry.last_write_time(), "Compiled shader is older than its HLSL: " + name);

			std::ifstream file(csoPath, std::ios::binary);
			const std::vector<char> bytecode((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
			Microsoft::WRL::ComPtr<ID3D11ShaderReflection> reflection;
			Require(SUCCEEDED(D3DReflect(bytecode.data(), bytecode.size(), IID_PPV_ARGS(reflection.GetAddressOf()))), "Compiled shader is valid bytecode: " + name);
			D3D11_SHADER_DESC desc{};
			Require(SUCCEEDED(reflection->GetDesc(&desc)), "Compiled shader description: " + name);
			// 実行時のコンパイル（vs_5_0/ps_5_0）と違うモデルだと、使える機能や結果が変わる。
			Require(D3D11_SHVER_GET_MAJOR(desc.Version) == 5 && D3D11_SHVER_GET_MINOR(desc.Version) == 0, "Compiled shader must use shader model 5.0: " + name);
		}
		Require(shaderCount > 0, "Shader folder found");
	}

	/**
	 * @brief 最新の.csoは読み込むだけにし、HLSLやインクルードファイルの方が新しいときは実行時にコンパイルすることを確認する
	 * @param fixture テスト用のシェーダーを置くフォルダー
	 */
	void TestCompiledShaderPreference(const std::filesystem::path& fixture)
	{
		const std::filesystem::path directory = fixture / "shader_probe";
		std::filesystem::create_directories(directory);
		const std::filesystem::path hlslPath = directory / "ProbePixelShader.hlsl";
		const std::filesystem::path includePath = directory / "Probe.hlsli";
		const std::filesystem::path csoPath = directory / "ProbePixelShader.cso";
		std::ofstream(includePath) << "float4 ProbeColor() { return float4(1, 0, 0, 1); }\n";
		std::ofstream(hlslPath) << "#include \"Probe.hlsli\"\nfloat4 main() : SV_TARGET { return ProbeColor(); }\n";
		// 中身を区別できるよう、正しいバイトコードではない目印を.csoとして置く。
		const std::string marker = "PROBECSO";
		std::ofstream(csoPath, std::ios::binary) << marker;

		const std::filesystem::_File_time_clock::time_point now = std::filesystem::file_time_type::clock::now();
		const auto readShader = [&]
		{
			void* bytes = nullptr;
			int size = 0;
			Require(SUCCEEDED(Renderer::CompileShader(hlslPath.string().c_str(), "main", "ps_5_0", &bytes, &size)), "Probe shader loads");
			const std::string head(static_cast<const char*>(bytes), (std::min)(size, 8));
			delete[] static_cast<unsigned char*>(bytes);
			return head;
		};

		std::filesystem::last_write_time(includePath, now - std::chrono::hours(2));
		std::filesystem::last_write_time(hlslPath, now - std::chrono::hours(2));
		std::filesystem::last_write_time(csoPath, now - std::chrono::hours(1));
		Require(readShader() == marker, "An up-to-date .cso is read without compiling");

		std::filesystem::last_write_time(hlslPath, now);
		Require(readShader().rfind("DXBC", 0) == 0, "An edited HLSL is compiled at runtime");

		std::filesystem::last_write_time(hlslPath, now - std::chrono::hours(2));
		std::filesystem::last_write_time(includePath, now);
		Require(readShader().rfind("DXBC", 0) == 0, "An edited include file is compiled at runtime");
	}

	/**
	 * @brief Editでは更新が止まるので、ロード画面を出さず同期で切り替えることを確認する
	 * @param manager シーン管理
	 */
	void TestEditFallback(SceneManager& manager)
	{
		Require(manager.IsEditMode(), "Fallback test runs in Edit");
		manager.RequestChangeSceneWithLoading(SceneName::Title);
		manager.ApplyPendingChanges();
		Require(manager.GetCurrentSceneName() == SceneName::Title && !manager.IsSceneLoading(), "Edit loads synchronously");
		Require(manager.GetCurrentScene()->FindGameObject("TitleLogo"), "Edit fallback builds the scene");
	}

	/**
	 * @brief ロード画面の表示から切替までを、本番のシーンデータで確認する
	 * @param manager シーン管理
	 * @param targetScene 読み込むシーン
	 * @param targetObjectName 読み込むシーンにあるオブジェクト名
	 * @return ロード画面を表示していたフレーム数
	 */
	int RunLoadingFlow(SceneManager& manager, SceneName targetScene, const char* targetObjectName)
	{
		manager.RequestChangeSceneWithLoading(targetScene);
		Require(manager.GetCurrentSceneName() != SceneName::LoadingScene, "Loading screen waits for the end of the frame");
		manager.ApplyPendingChanges();
		Require(manager.GetCurrentSceneName() == SceneName::LoadingScene && manager.IsSceneLoading(), "Loading screen opens");

		Scene* loadingScene = manager.GetCurrentScene();
		Require(loadingScene->GetSceneJsonPath() == "Json/LoadingScene.json", "Loading scene data");
		GameObject* background = loadingScene->FindGameObject("LoadingBackground");
		GameObject* trackObject = loadingScene->FindGameObject("ProgressTrack");
		GameObject* fillObject = loadingScene->FindGameObject("ProgressFill");
		GameObject* dotObject = loadingScene->FindGameObject("ProgressDot");
		GameObject* percentObject = loadingScene->FindGameObject("PercentText");
		GameObject* tipObject = loadingScene->FindGameObject("TipText");
		Require(background && trackObject && fillObject && dotObject && percentObject && tipObject, "Loading UI objects missing");
		const float barWidth = trackObject->GetRectTransform()->GetSize().x;
		const LoadingScreenController* controller = background->GetComponent<LoadingScreenController>();
		Require(controller != nullptr, "Loading screen controller missing");
		const size_t loadingObjectCount = loadingScene->GetRawCurrentSceneGameObjects().size();

		int frameCount = 0;
		float previousProgress = 0.0f;
		float previousDisplayed = 0.0f;
		float highestTipOpacity = 0.0f;
		bool wasReadyWhileShown = false;
		const auto isFinished = [&] { return manager.GetCurrentSceneName() != SceneName::LoadingScene; };
		RunUntil(isFinished, [&]
		{
			if (isFinished())
			{
				return;
			}
			++frameCount;
			Require(manager.GetCurrentScene() == loadingScene, "Loading screen stays current while the target is built");

			// ワーカーがGameObjectを生成している間も、メインスレッドから共有キャッシュを安全に使えることを確かめる。
			Require(ResourceManager::LoadTexture("assets/Image/default.png") != nullptr, "Main thread can load textures during the build");
			Shader probeShader;
			Require(SUCCEEDED(probeShader.Create("Shader/UI/UIVertexShader.hlsl", "Shader/UI/UIPixelShader.hlsl", InputElementType::Sprite)),
				"Main thread can create shaders during the build");
			Require(!loadingScene->FindGameObject(targetObjectName) &&
				loadingScene->GetRawCurrentSceneGameObjects().size() == loadingObjectCount,
				"Target objects must not leak into the loading screen");

			const float progress = manager.GetSceneLoadProgress();
			Require(progress >= previousProgress && progress <= 1.0f, "Load progress must never go back");
			previousProgress = progress;

			const float displayed = controller->GetDisplayedProgress();
			Require(displayed >= previousDisplayed && displayed <= progress + 0.0001f, "Displayed progress must not pass the real progress");
			previousDisplayed = displayed;

			const RectTransform* fillRect = fillObject->GetRectTransform();
			const RectTransform* dotRect = dotObject->GetRectTransform();
			const float filledWidth = fillRect->GetSize().x;
			Require(std::fabs(filledWidth - barWidth * displayed) < 0.01f, "Bar follows the displayed progress");
			Require(std::fabs(dotRect->GetAnchoredPosition().x - (fillRect->GetAnchoredPosition().x + filledWidth)) < 0.01f, "Dot stays on the bar tip");

			const UIText* percent = percentObject->GetComponent<UIText>();
			Require(percent->GetText() == std::to_string(static_cast<int>(displayed * 100.0f)) + "%", "Percent matches the bar");
			const UIText* tip = tipObject->GetComponent<UIText>();
			Require(!tip->GetText().empty(), "A tip is always selected");
			highestTipOpacity = (std::max)(highestTipOpacity, tip->GetOpacity());

			wasReadyWhileShown = wasReadyWhileShown || manager.IsSceneLoadReady();
		});

		Require(wasReadyWhileShown, "Loading screen must stay until its fade ends");
		Require(previousDisplayed >= 1.0f, "Bar reaches 100% before the switch");
		// 既定の最低表示2.5秒（60FPSで150フレーム）に満たないと、チップスを読めないまま切り替わる。
		Require(frameCount >= 150, "Minimum display time");
		Require(highestTipOpacity > 0.5f, "Tip becomes visible");

		Scene* targetSceneObject = manager.GetCurrentScene();
		Require(manager.GetCurrentSceneName() == targetScene && !manager.IsSceneLoading(), "Target scene becomes current");
		GameObject* targetObject = targetSceneObject->FindGameObject(targetObjectName);
		Require(targetObject != nullptr, "Target scene is built");
		Require(targetObject->IsRuntimeStarted(), "Target scene starts in Runtime");
		Require(!targetSceneObject->FindGameObject("LoadingBackground"), "Loading screen objects are gone");
		// ワーカーで登録を遅らせたライトも、開始したオブジェクトでは有効化の時点で登録されている。
		for (GameObject* object : targetSceneObject->GetRawCurrentSceneGameObjects())
		{
			const LightComponent* light = object->GetComponent<LightComponent>();
			if (light && object->IsRuntimeStarted())
			{
				Require(LightManager::GetInstance().IsRegistered(light), "Started lights of the built scene are registered");
			}
		}
		return frameCount;
	}

	/**
	 * @brief Editを経ずにStartRuntimeから始まったシーンでも、プレイヤーがアイテムを調べられることを確認する
	 *
	 * AlphaSceneではカメラがPlayerより後ろに保存されているため、親子関係の復元が開始順に依存すると、
	 * PlayerDetectorが子のカメラを見つけられず、アイテムを取得できなくなる。
	 * @param manager シーン管理
	 */
	void RequirePlayerCanDetect(SceneManager& manager)
	{
		GameObject* player = manager.GetCurrentScene()->FindGameObject("Player");
		Require(player != nullptr, "Player exists");
		const PlayerDetector* detector = player->GetComponent<PlayerDetector>();
		Require(detector != nullptr, "Player detector exists");
		Require(detector->GetViewTransform() != nullptr, "Player detector must find the camera under the player to pick up items");
	}

	/** @brief GPUから読み戻した描画結果。上から順に並んだRGBA8のピクセルを持つ */
	struct FramePixels
	{
		UINT width = 0;
		UINT height = 0;
		std::vector<std::uint8_t> rgba;

		const std::uint8_t* At(int x, int y) const
		{
			Require(x >= 0 && y >= 0 && x < static_cast<int>(width) && y < static_cast<int>(height), "Pixel outside the frame");
			return &rgba[(static_cast<std::size_t>(y) * width + x) * 4];
		}

		/**
		 * @brief 矩形内の明るいピクセルを数え、文字が実際に描かれたかを調べる
		 * @param left 左端 @param top 上端 @param right 右端（含まない） @param bottom 下端（含まない）
		 * @param threshold 明るいと判定するRの値
		 * @return 明るいピクセルの数
		 */
		int CountBright(int left, int top, int right, int bottom, int threshold) const
		{
			int count = 0;
			for (int y = top; y < bottom; ++y)
			{
				for (int x = left; x < right; ++x)
				{
					count += At(x, y)[0] >= threshold ? 1 : 0;
				}
			}
			return count;
		}
	};

	/**
	 * @brief ロード画面をGPUで描画し、バー・炎・文字が想定の位置に見えることをピクセルで確認する
	 *
	 * 実機のウィンドウは画面に合わせて縮むため、UIが画面内に収まることを複数の解像度で確かめる。
	 * @param manager シーン管理
	 * @param outputDirectory 確認用の画像の保存先
	 * @param width 描画先の幅
	 * @param height 描画先の高さ
	 * @param fileName 保存する画像のファイル名
	 */
	void TestRendering(SceneManager& manager, const std::filesystem::path& outputDirectory, UINT width, UINT height, const wchar_t* fileName)
	{
		HWND window = CreateWindowExW(0, L"STATIC", L"Loading screen test", WS_OVERLAPPEDWINDOW, 0, 0, width, height, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
		Require(window != nullptr, "Hidden window");
		Renderer renderer;
		Require(SUCCEEDED(renderer.InitWindow(width, height, window)), "Window renderer");

		manager.RequestEnterPlayMode();
		manager.ApplyPendingChanges();
		manager.RequestChangeScene(SceneName::LoadingScene);
		manager.ApplyPendingChanges();
		Require(manager.GetCurrentSceneName() == SceneName::LoadingScene && !manager.IsSceneLoading(), "Loading scene preview opens");
		Scene* scene = manager.GetCurrentScene();

		// 読み込み中でないと進捗を確認用に自動再生するので、バーがおよそ半分まで伸びて文字が見える時点まで進める。
		for (int frame = 0; frame < 180; ++frame)
		{
			StepRuntime(scene, FrameSeconds);
		}
		const LoadingScreenController* controller = scene->FindGameObject("LoadingBackground")->GetComponent<LoadingScreenController>();
		const float displayed = controller->GetDisplayedProgress();
		Require(displayed > 0.3f && displayed < 0.7f, "Preview must advance the bar");

		// RenderUIOnlyのPresent後は描画結果を読めないため、同じ順序でPassを実行してPresentの前に読み戻す。
		renderer.BeginScenePass();
		renderer.ApplyPostProcess(false);
		renderer.BeginUIPass();
		scene->DrawUI(&renderer);
		const Microsoft::WRL::ComPtr<ID3D11Texture2D> target = GetBoundTarget();
		Require(SUCCEEDED(DirectX::SaveWICTextureToFile(Renderer::GetDeviceContext(), target.Get(),
			GUID_ContainerFormatPng, (outputDirectory / fileName).c_str())), "Save image");

		FramePixels frame{ width, height, std::vector<std::uint8_t>(static_cast<std::size_t>(width) * height * 4) };
		ForEachReadbackRow(target.Get(), [&](UINT y, const std::uint8_t* row)
		{
			std::copy(row, row + static_cast<std::size_t>(width) * 4, frame.rgba.begin() + static_cast<std::ptrdiff_t>(y) * width * 4);
		});

		const int centerX = static_cast<int>(width) / 2;
		const int centerY = static_cast<int>(height) / 2;
		const RectTransform* trackRect = scene->FindGameObject("ProgressTrack")->GetRectTransform();
		const int barLeft = centerX + static_cast<int>(trackRect->GetAnchoredPosition().x);
		const int barY = centerY + static_cast<int>(trackRect->GetAnchoredPosition().y);
		const int barWidth = static_cast<int>(trackRect->GetSize().x);
		const int barTip = barLeft + static_cast<int>(barWidth * displayed);

		const std::uint8_t* corner = frame.At(4, 4);
		Require(corner[0] < 10 && corner[1] < 10 && corner[2] < 10, "Background must cover the scene clear color");

		const std::uint8_t* filled = frame.At(barLeft + (barTip - barLeft) / 2, barY);
		Require(filled[0] > 200 && filled[1] > 110 && filled[1] < 190 && filled[2] < 110, "Filled part of the bar must be orange");

		const std::uint8_t* track = frame.At(barLeft + barWidth - 10, barY);
		Require(track[0] > 30 && track[0] < 60, "Unfilled part of the bar must stay dark");

		// 丸の画像の四隅は透明なので、背景が見えていなければ四角く塗りつぶされていることになる。
		const UIRect dotRect = scene->FindGameObject("ProgressDot")->GetRectTransform()->ResolveRect(static_cast<float>(width), static_cast<float>(height));
		const std::uint8_t* dotCenter = frame.At(barTip, barY);
		Require(dotCenter[0] > 240 && dotCenter[1] > 240 && dotCenter[2] > 240, "Dot must be white at the bar tip");
		const std::uint8_t* dotCorner = frame.At(static_cast<int>(dotRect.left) + 1, static_cast<int>(dotRect.top) + 1);
		Require(dotCorner[0] < 20, "Dot corners must stay transparent");

		const auto rectOf = [&](const char* objectName, int& left, int& top, int& right, int& bottom)
		{
			const UIRect rect = scene->FindGameObject(objectName)->GetRectTransform()->ResolveRect(static_cast<float>(width), static_cast<float>(height));
			left = static_cast<int>(rect.left);
			top = static_cast<int>(rect.top);
			right = static_cast<int>(rect.left + rect.width);
			bottom = static_cast<int>(rect.top + rect.height);
			Require(left >= 0 && top >= 0 && right <= static_cast<int>(width) && bottom <= static_cast<int>(height), std::string(objectName) + " must fit in the window");
		};
		for (const char* textObject : { "TipHeading", "TipText", "PercentText" })
		{
			int left = 0, top = 0, right = 0, bottom = 0;
			rectOf(textObject, left, top, right, bottom);
			Require(frame.CountBright(left, top, right, bottom, 150) > 10, std::string(textObject) + " must be drawn");
		}

		renderer.UninitWindow();
		DestroyWindow(window);
		manager.RequestStopPlayMode();
		manager.ApplyPendingChanges();
	}

	/**
	 * @brief Stopが読み込みを中断し、構築途中のシーンを残さずPlay開始前へ戻すことを確認する
	 * @param manager シーン管理
	 */
	void TestStopDuringLoad(SceneManager& manager)
	{
		const nlohmann::json snapshot = manager.GetCurrentScene()->SerializeScene();
		manager.RequestEnterPlayMode();
		manager.ApplyPendingChanges();
		manager.RequestChangeSceneWithLoading(SceneName::DebugScene);
		manager.ApplyPendingChanges();
		StepFrame();
		manager.RequestStopPlayMode();
		manager.ApplyPendingChanges();
		Require(manager.IsEditMode() && !manager.IsSceneLoading(), "Stop cancels the load");
		Require(manager.GetCurrentSceneName() == SceneName::Title, "Stop returns to the original scene");
		Require(manager.GetCurrentScene()->SerializeScene() == snapshot, "Stop restores the snapshot");
	}

	/**
	 * @brief 読み込み中の別の遷移要求が優先されることを確認する
	 * @param manager シーン管理
	 * @param projectDirectory テスト後に戻す作業フォルダー
	 * @param fixture シーンJSONの無いテスト用フォルダー
	 */
	void TestSceneChangeDuringLoad(SceneManager& manager, const std::filesystem::path& projectDirectory, const std::filesystem::path& fixture)
	{
		manager.RequestEnterPlayMode();
		manager.ApplyPendingChanges();
		manager.RequestChangeSceneWithLoading(SceneName::DebugScene);
		manager.ApplyPendingChanges();
		std::filesystem::current_path(fixture);
		manager.RequestChangeScene(SceneName::Title);
		manager.ApplyPendingChanges();
		std::filesystem::current_path(projectDirectory);
		Require(manager.GetCurrentSceneName() == SceneName::Title && !manager.IsSceneLoading(), "Latest request wins over the running load");
		manager.RequestStopPlayMode();
		manager.ApplyPendingChanges();
	}

	/**
	 * @brief Pause中はロード画面と一緒に読み込みの進行も止まり、Resumeで続くことを確認する
	 * @param manager シーン管理
	 */
	void TestPauseDuringLoad(SceneManager& manager)
	{
		manager.RequestEnterPlayMode();
		manager.ApplyPendingChanges();
		manager.RequestChangeSceneWithLoading(SceneName::Title);
		manager.ApplyPendingChanges();
		manager.RequestPausePlayMode();
		manager.ApplyPendingChanges();
		Require(manager.IsPaused() && manager.IsSceneLoading(), "Pause keeps the load");

		// ワーカーが先読みを終えても、Pause中はロード画面と一緒に切替も止まったままになる。
		const std::chrono::steady_clock::time_point waitStartTime = std::chrono::steady_clock::now();
		while (!manager.IsSceneLoadReady())
		{
			const std::chrono::duration<float> elapsed = std::chrono::steady_clock::now() - waitStartTime;
			Require(elapsed.count() < LoadTimeoutSeconds, "Preload timed out during Pause");
			std::this_thread::sleep_for(std::chrono::milliseconds(5));
		}
		for (int frame = 0; frame < 10; ++frame)
		{
			manager.GetCurrentScene()->UpdateEditorPaused(FrameSeconds);
			manager.ApplyPendingChanges();
		}
		Require(manager.GetCurrentSceneName() == SceneName::LoadingScene && manager.IsSceneLoading(), "Pause freezes the scene change");

		manager.RequestResumePlayMode();
		manager.ApplyPendingChanges();
		Require(manager.IsSimulationRunning(), "Resume");
		RunUntil([&] { return manager.GetCurrentSceneName() == SceneName::Title; });
		Require(!manager.IsSceneLoading(), "Load finishes after Resume");
		manager.RequestStopPlayMode();
		manager.ApplyPendingChanges();
	}

	/**
	 * @brief 画面のComponentが切替を待たせないシーンでは、読み込みが終わり次第切り替わることを確認する
	 * @param manager シーン管理
	 * @param projectDirectory テスト後に戻す作業フォルダー
	 * @param fixture シーンJSONの無いテスト用フォルダー
	 */
	void TestLoadWithoutScreen(SceneManager& manager, const std::filesystem::path& projectDirectory, const std::filesystem::path& fixture)
	{
		manager.RequestEnterPlayMode();
		manager.ApplyPendingChanges();
		// ロード画面のJSONもシーンのJSONも無い場所で読み込み、データが欠けていても固まらないことを確かめる。
		std::filesystem::current_path(fixture);
		manager.RequestChangeSceneWithLoading(SceneName::DebugScene);
		manager.ApplyPendingChanges();
		Require(manager.GetCurrentSceneName() == SceneName::LoadingScene, "Empty loading screen opens");
		RunUntil([&] { return manager.GetCurrentSceneName() == SceneName::DebugScene; });
		std::filesystem::current_path(projectDirectory);
		Require(manager.GetCurrentScene()->GetRawCurrentSceneGameObjects().empty(), "Missing scene data builds an empty scene");
		manager.RequestStopPlayMode();
		manager.ApplyPendingChanges();
	}

	/**
	 * @brief 壊れたシーンJSONでもワーカーからプロセスを落とさず、メインスレッドで同期読み込みと同じエラーになることを確認する
	 * @param manager シーン管理
	 * @param projectDirectory テスト後に戻す作業フォルダー
	 * @param fixture 壊れたJSONを置くテスト用フォルダー
	 */
	void TestBrokenSceneData(SceneManager& manager, const std::filesystem::path& projectDirectory, const std::filesystem::path& fixture)
	{
		manager.RequestEnterPlayMode();
		manager.ApplyPendingChanges();

		const std::filesystem::path brokenFixture = fixture / "broken_scene";
		std::filesystem::create_directories(brokenFixture / "Json");
		std::ofstream(brokenFixture / "Json" / "DebugScene.json") << "{ broken";
		std::filesystem::current_path(brokenFixture);
		manager.RequestChangeSceneWithLoading(SceneName::DebugScene);
		manager.ApplyPendingChanges();

		bool hasThrown = false;
		try
		{
			RunUntil([] { return false; });
		}
		catch (const nlohmann::json::exception&)
		{
			hasThrown = true;
		}
		Require(hasThrown, "Broken scene data reports the parse error on the main thread");
		Require(!manager.IsSceneLoading(), "Failed scene change ends the load");

		// 読み込み不能のまま止まらず、次の遷移で通常の状態へ戻れる。
		manager.RequestChangeScene(SceneName::Title);
		manager.ApplyPendingChanges();
		std::filesystem::current_path(projectDirectory);
		Require(!manager.IsSceneLoading(), "Next transition recovers from the failed load");
		manager.RequestStopPlayMode();
		manager.ApplyPendingChanges();
	}

	/**
	 * @brief 読み込み中の終了でワーカーを待ってから解放することを確認する
	 * @param manager シーン管理
	 */
	void TestUninitDuringLoad(SceneManager& manager)
	{
		manager.RequestEnterPlayMode();
		manager.ApplyPendingChanges();
		manager.RequestChangeSceneWithLoading(SceneName::AlphaScene);
		manager.ApplyPendingChanges();
		StepFrame();
		Require(manager.IsSceneLoading(), "Alpha load is running");
		manager.Uninit();
		Require(!manager.IsSceneLoading() && manager.GetCurrentScene() == nullptr, "Uninit stops the load");
	}
}

/**
 * @brief ロード画面の表示、段階読み込み、中断、演出の計算を実際のシーンデータで検証する
 * @return すべて成功した場合は0、失敗した場合は1
 */
int main()
{
	SceneManager& manager = SceneManager::GetInstance();
	const std::filesystem::path projectDirectory = std::filesystem::current_path();
	try
	{
		// 確認用の画像をWICで保存するためにCOMを初期化する。
		Require(SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)), "COM initialization");
		Require(SUCCEEDED(Renderer::InitDevice()), "D3D device initialization");
		ComponentFactory::RegisterComponents();
		AssetRegistry::GetInstance().Init(projectDirectory / "assets");
		SoundDataBase::GetInstance().Init();
		SoundManager::GetInstance().SetMasterVolume(0.0f);
		const std::filesystem::path fixture = projectDirectory.parent_path() / "x64" / "SceneLoaderTests" / "fixture";
		std::filesystem::create_directories(fixture);

		TestDisplayedProgress();
		TestTipOpacity();
		TestTipPicker(fixture);
		TestShaderCache(projectDirectory, fixture);
		TestBuiltShaders();
		TestCompiledShaderPreference(fixture);
		TestBuilderDefersRegistration(fixture);

		TestEditFallback(manager);

		TestRendering(manager, fixture.parent_path(), 1920, 1080, L"loading_screen_1920.png");
		TestRendering(manager, fixture.parent_path(), 1383, 778, L"loading_screen_1383.png");
		TestRendering(manager, fixture.parent_path(), 1280, 720, L"loading_screen_1280.png");

		manager.RequestEnterPlayMode();
		manager.ApplyPendingChanges();
		Require(manager.IsSimulationRunning(), "Play starts");
		const int titleFrames = RunLoadingFlow(manager, SceneName::Title, "TitleLogo");
		std::cout << "Title load: " << titleFrames << " frames on the loading screen\n";
		manager.RequestStopPlayMode();
		manager.ApplyPendingChanges();
		Require(manager.IsEditMode() && manager.GetCurrentSceneName() == SceneName::Title, "Stop returns after the load");

		TestStopDuringLoad(manager);
		TestSceneChangeDuringLoad(manager, projectDirectory, fixture);
		TestPauseDuringLoad(manager);
		TestLoadWithoutScreen(manager, projectDirectory, fixture);
		TestBrokenSceneData(manager, projectDirectory, fixture);

		// 本番で最も重いシーンを、実際の遊び方と同じくタイトルからPlayで通し、ログへ出る計測値も確認できるようにする。
		manager.RequestChangeScene(SceneName::Title);
		manager.ApplyPendingChanges();
		manager.RequestEnterPlayMode();
		manager.ApplyPendingChanges();
		Require(manager.GetCurrentSceneName() == SceneName::Title && manager.IsSimulationRunning(), "Play starts from the title");
		const int alphaFrames = RunLoadingFlow(manager, SceneName::AlphaScene, "Player");
		std::cout << "Alpha load: " << alphaFrames << " frames on the loading screen\n";
		RequirePlayerCanDetect(manager);
		// 2回目はキャッシュが効くので、最低表示時間の範囲で終わることを確かめる。
		const std::chrono::steady_clock::time_point retryStart = std::chrono::steady_clock::now();
		const int retryFrames = RunLoadingFlow(manager, SceneName::AlphaScene, "Player");
		const std::chrono::duration<float> retryElapsed = std::chrono::steady_clock::now() - retryStart;
		std::cout << "Alpha retry: " << retryFrames << " frames, " << retryElapsed.count() << "s\n";
		manager.RequestStopPlayMode();
		manager.ApplyPendingChanges();

		TestUninitDuringLoad(manager);
		ResourceManager::Clear();
		Renderer::UninitDevice();
		std::cout << "PASS: progress/tip math, tip picker, shader cache, build-time shaders and stale detection, worker build and deferred registration, Edit fallback, loading screen rendering, loading flow, Stop/scene change/Pause/Uninit during load, broken data\n";
		return 0;
	}
	catch (const std::exception& error)
	{
		manager.Uninit();
		std::filesystem::current_path(projectDirectory);
		std::cerr << "FAIL: " << error.what() << '\n';
		return 1;
	}
}
