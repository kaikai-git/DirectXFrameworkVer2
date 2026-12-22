#include "CameraComponent.h"
#include "Component/Animation/Animator.h"
#include "Component/Common/MeshRenderer.h"
#include "Component/Common/ParticleEmitter.h"
#include "Component/Common/SkeletalMeshRenderer.h"
#include "Component/Environment/CurtainRenderer.h"
#include "Component/Environment/GravityDropEmitter.h"
#include "Component/Environment/RippleSurface.h"
#include "Component/UI/RectTransform.h"
#include "ComponentFactory.h"
#include "GameObject.h"
#include "Physics/Physics.h"
#include "RenderTestSupport.h"
#include "RuntimeTestSupport.h"
#include "Scene.h"
#include "ScreenGrab.h"
#include "StaticMesh.h"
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
		const Microsoft::WRL::ComPtr<ID3D11Texture2D> target = GetBoundTarget();

		std::vector<std::uint8_t> pixels;
		const int width = renderer.GetWidth();
		pixels.reserve(width * renderer.GetHeight() * 3);
		ForEachReadbackRow(target.Get(), [&](UINT, const std::uint8_t* row)
		{
			// 影の比較には色だけを使い、描画先に残るアルファ値は集計から外す。
			for (int x = 0; x < width; ++x)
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
			const Microsoft::WRL::ComPtr<ID3D11Texture2D> composed = GetBoundTarget();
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
	 * @brief 夜空に描かれた月がタイトルロゴの上に収まり、周囲の空より明るく見えることを確かめる
	 * @param skyToClip 夜空モデルのローカル座標からクリップ空間への変換行列
	 * @param visible 通常の描画結果
	 * @param hidden 夜空を非表示にした描画結果
	 * @details
	 * - 夜空テクスチャの月面とその外側をゲームカメラへ投影する
	 * - 月面が窓の手前の物に隠れていないことと、輪郭に明暗差があることを確認する
	 * - 月の上下で夜空の明るさを比較し、月から離れるほど光が弱くなることを確認する
	 */
	void TestMoonVisibility(const Matrix& skyToClip, const std::vector<std::uint8_t>& visible,
		const std::vector<std::uint8_t>& hidden)
	{
		const Vector3 moonCenter(160.0f, 94.0f, -220.0f);
		const Vector3 centerNdc = Vector3::Transform(moonCenter, skyToClip);
		Require(centerNdc.x > -0.72f && centerNdc.x < -0.28f && centerNdc.y > 0.54f && centerNdc.y < 0.61f,
			"Moon is above the title logo");
		const auto pixelIndex = [&](float offsetX, float offsetY)
		{
			// 月のテクスチャ上の位置を基準にすると、夜空モデルの移動や拡縮も検証に含められる。
			const Vector3 ndc = Vector3::Transform(moonCenter + Vector3(offsetX, offsetY, 0.0f), skyToClip);
			Require(ndc.x > -1.0f && ndc.x < 1.0f && ndc.y > -1.0f && ndc.y < 1.0f &&
				ndc.z > 0.0f && ndc.z < 1.0f, "Moon and halo samples are on screen");
			const int x = static_cast<int>((1.0f + ndc.x) * 0.5f * Width);
			const int y = static_cast<int>((1.0f - ndc.y) * 0.5f * Height);
			return (y * Width + x) * 3;
		};
		// 月の半径はローカル座標で約5.7。輪郭を挟む4方向で同じ色チャンネルの明るさを比べる。
		for (const Vector2& direction : { Vector2::UnitX, -Vector2::UnitX, Vector2::UnitY, -Vector2::UnitY })
		{
			const int disk = pixelIndex(direction.x * 3.0f, direction.y * 3.0f);
			const int sky = pixelIndex(direction.x * 7.5f, direction.y * 7.5f);
			Require(visible[disk + 1] > hidden[disk + 1] + 12, "Moon is visible through the window");
			Require(visible[disk + 1] > visible[sky + 1] + 8, "Moon stands out from the surrounding sky");
		}
		// 窓の縦桟を避けて月の上下の空を調べ、光の中心が月面から上下にずれた場合を検出する。
		for (float directionY : { -1.0f, 1.0f })
		{
			const int nearSky = pixelIndex(0.0f, directionY * 9.0f);
			const int farSky = pixelIndex(0.0f, directionY * 22.0f);
			Require(visible[nearSky + 1] > visible[farSky + 1] + 8, "Sky glow fades away from the moon");
		}
	}

	/**
	 * @brief タイトルのカメラから窓枠、屋外、カーテンが見えることを確かめる
	 * @param renderer 撮影に使うRenderer
	 * @param scene 保存済みのタイトルシーン
	 * @param camera タイトルのゲームカメラ
	 * @param visible 通常の描画結果
	 * @details
	 * - 窓枠、夜空、左右のカーテンを個別に非表示にして撮影する
	 * - 通常の描画と比較し、壁の裏に隠れたり画角から外れたりしていないことを確認する
	 */
	void TestWindowVisibility(Renderer& renderer, Scene& scene, CameraComponent& camera,
		const std::vector<std::uint8_t>& visible)
	{
		for (const char* name : { "TitleOpenWindow", "TitleNightSky", "TitleCurtain", "TitleCurtainLeft" })
		{
			GameObject* object = scene.FindGameObject(name);
			Require(object != nullptr, "Title window objects are present");
			renderer.GetViewFilter().Hide(object);
			const std::vector<uint8_t> hidden = Capture(renderer, scene, camera);
			renderer.GetViewFilter().Clear();
			Require(CountChangedPixels(visible, hidden) > 500, name);
			if (object->GetName() == "TitleNightSky")
			{
				TestMoonVisibility(object->GetTransform()->GetWorldMatrix() * camera.GetViewMatrix() * camera.GetProjectionMatrix(),
					visible, hidden);
			}
		}
	}

	/**
	 * @brief カーテンレールが窓の上を左右にまたぎ、両端の受け金具が室内の壁面に接していることを確かめる
	 * @param scene タイトルシーン
	 * @details
	 * - 窓の外枠とレールの頂点をワールド座標で比較する
	 * - 左右で別々に壁へレイを飛ばし、金具の背面が実際の壁に接していることを確かめる
	 */
	void TestCurtainRailMount(Scene& scene)
	{
		GameObject* frame = scene.FindGameObject("HouseKitchenWindowFrame");
		GameObject* rod = scene.FindGameObject("TitleCurtainRod");
		GameObject* wall = scene.FindGameObject("HouseKitchenFront");
		Require(frame && rod && wall, "Window mounting geometry exists");
		MeshRenderer* frameRenderer = frame->GetComponent<MeshRenderer>();
		MeshRenderer* rodRenderer = rod->GetComponent<MeshRenderer>();
		MeshRenderer* wallRenderer = wall->GetComponent<MeshRenderer>();
		Require(frameRenderer && frameRenderer->GetStaticMesh() && rodRenderer && rodRenderer->GetStaticMesh()
			&& wallRenderer, "Window mounting geometry is loaded");

		// この窓の外枠はワールドのXY平面に沿っているため、両端と上辺をX、Yの範囲から求められる。
		const Matrix frameWorld = frame->GetTransform()->GetWorldMatrix();
		const MeshBounds& bounds = frameRenderer->GetStaticMesh()->GetBounds();
		const Vector3 frameMin = Vector3::Transform(bounds.min, frameWorld);
		const Vector3 frameMax = Vector3::Transform(bounds.max, frameWorld);
		const Matrix rodWorld = rod->GetTransform()->GetWorldMatrix();
		bool hasLeftMount = false;
		bool hasRightMount = false;
		constexpr float ProbeLength = 0.08f;
		for (const Vertex3D& vertex : rodRenderer->GetStaticMesh()->GetVertices())
		{
			const Vector3 point = Vector3::Transform(vertex.position, rodWorld);
			Require(point.y > frameMax.y, "Entire rail and brackets clear the window head");
			// 受け金具は窓枠の外側に固定するため、開口の上を通る棒の頂点は接触判定から除く。
			if (point.x >= frameMin.x && point.x <= frameMax.x) continue;

			// 頂点の前後を短いレイで挟み、FBXの丸め誤差は許しつつ壁から浮いた受け金具を検出する。
			const Physics::Ray probe{ point + Vector3::UnitZ * (ProbeLength * 0.5f), -Vector3::UnitZ, ProbeLength };
			float distance = 0.0f;
			if (wallRenderer->RaycastMesh(probe, distance))
			{
				hasLeftMount |= point.x > frameMax.x;
				hasRightMount |= point.x < frameMin.x;
			}
		}
		Require(hasLeftMount && hasRightMount, "Rail brackets contact the wall beyond both jambs");
	}

	/**
	 * @brief 液面モデルのくぼみと、離れた滴の輪郭で着水判定を確認する
	 * @param pool タイトルの血だまり
	 * @details
	 * - 液面がMeshRendererとしてモデルを持ち、選択用のレイを受け取れることを確かめる
	 * - モデルのくぼみ、離れた滴、その手前の隙間を調べ、描画範囲内だけで波紋が出ることを確かめる
	 */
	void TestModelContour(GameObject& pool)
	{
		MeshRenderer* meshRenderer = pool.GetComponent<MeshRenderer>();
		RippleSurface* surface = pool.GetComponent<RippleSurface>();
		Require(surface && meshRenderer == surface, "Blood pool uses MeshRenderer for the surface");
		const std::shared_ptr<StaticMesh> mesh = meshRenderer->GetStaticMesh();
		Require(mesh && mesh->GetBounds().IsValid(), "Blood pool has a model");
		const MeshBounds& bounds = mesh->GetBounds();
		const Vector3 size = bounds.GetSize();
		const Matrix world = pool.GetTransform()->GetWorldMatrix();
		const auto impactAt = [&](const Vector2& uvOffset)
		{
			// 選択用と着水用で同じレイを使い、液面上の交点まで一致するか調べる。
			const Vector3 local = bounds.GetCenter() + Vector3(uvOffset.x * size.x, 0.0f, uvOffset.y * size.z);
			constexpr float ProbeHeight = 4.0f;
			const Vector3 origin = Vector3::Transform(local, world) + Vector3::Up * ProbeHeight;
			const Physics::Ray ray{ origin, Vector3::Down, ProbeHeight * 2.0f };
			float meshDistance = 0.0f;
			Vector3 position;
			const bool hit = surface->TryImpact(ray, position);
			Require(hit == meshRenderer->RaycastMesh(ray, meshDistance), "Impact matches mesh picking");
			if (hit) Require(std::abs(origin.y - meshDistance - position.y) < 0.001f, "Splash and mesh intersection coincide");
			return hit;
		};

		const size_t initial = surface->GetActiveRippleCount();
		// くぼみや隙間を輪郭で埋めてしまうと、床の上でも波紋が出るため、離れた滴とその手前をそれぞれ調べる。
		Require(!impactAt(Vector2(0.36f, 0.12f)) &&
			!impactAt(Vector2(0.37f, -0.09f)) && surface->GetActiveRippleCount() == initial,
			"The dry inlet and the gap before the detached drop must reject impacts");
		Require(impactAt(Vector2(0.4297f, -0.0833f)) && surface->GetActiveRippleCount() == initial + 1,
			"The detached drop must accept the impact");
	}

	/**
	 * @brief 滴と飛沫を同じ経過時間だけ更新し、着水がフレームレートによって変わらないか調べる
	 * @param scene タイトルシーン
	 * @param fps 更新回数（1秒あたり）
	 * @details
	 * - テスト用の落下間隔で液面と滴を初期化し、3秒間進める
	 * - 着水による波紋と飛沫の数を確認し、シーンに保存した滴の設定を戻す
	 */
	void TestImpact(Scene& scene, int fps)
	{
		GameObject* pool = scene.FindGameObject("BloodPool");
		RippleSurface* surface = pool->GetComponent<RippleSurface>();
		ParticleEmitter* splash = pool->GetComponent<ParticleEmitter>();
		GravityDropEmitter* drop = scene.FindGameObject("BloodDrip")->GetComponent<GravityDropEmitter>();
		// シーンで落下間隔を調整しても、同時に複数の波紋が残る条件で各フレームレートを比較する。
		const nlohmann::json sceneDropSettings = drop->SaveComponent();
		nlohmann::json repeatSettings = sceneDropSettings;
		repeatSettings["Interval"] = 0.56f;
		drop->LoadComponent(repeatSettings);
		surface->StartRuntime();
		splash->StartRuntime();
		drop->StartRuntime();
		bool sawSplash = false;
		for (int frame = 0; frame < fps * 3; ++frame)
		{
			StepRuntime(scene, 1.0f / fps);
			const std::size_t count = splash->GetParticleSystem().GetParticles().size();
			sawSplash = sawSplash || count > 0;
			Require(count <= 64, "Splash budget");
		}
		Require(sawSplash && surface->GetActiveRippleCount() == 4, "Repeated impacts produce overlapping ripples and splash");
		Vector3 position;
		const Physics::Ray outside{ pool->GetTransform()->GetWorldPosition() + Vector3(50.0f, 1.0f, 0.0f), Vector3::Down, 2.0f };
		Require(!surface->TryImpact(outside, position), "Reject exterior hit");
		std::cout << fps << " Hz: " << surface->GetActiveRippleCount() << " active ripples\n";
		drop->LoadComponent(sceneDropSettings);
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
		ID3D11DeviceContext* context = Renderer::GetDeviceContext();
		Matrix view = renderer.GetViewMatrix();
		Matrix projection = renderer.GetProjectionMatrix();
		const std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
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
 * - 縮小した画面でロゴとメニューの矩形を検証し、報告された解像度でUIを含む画面を保存する
 */
int main()
{
	SceneManager& manager = SceneManager::GetInstance();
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
		TestCurtainRailMount(*scene);
		TestModelContour(*scene->FindGameObject("BloodPool"));
		for (int fps : { 30, 60, 120 }) TestImpact(*scene, fps);
		GameObject* pool = scene->FindGameObject("BloodPool");
		RippleSurface* surface = pool->GetComponent<RippleSurface>();
		ParticleEmitter* splash = pool->GetComponent<ParticleEmitter>();
		const size_t rippleCount = surface->GetActiveRippleCount();
		const std::size_t splashCount = splash->GetParticleSystem().GetParticles().size();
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

		CameraComponent* camera = scene->FindGameObject("Camera0")->GetComponent<CameraComponent>();
		GameObject* warden = scene->FindGameObject("TitleWarden");
		SkeletalMeshRenderer* skeletal = warden->GetComponent<SkeletalMeshRenderer>();
		CurtainRenderer* curtain = scene->FindGameObject("TitleCurtain")->GetComponent<CurtainRenderer>();
		const std::filesystem::path output = std::filesystem::current_path().parent_path() / "x64/TitleEffectsTests";
		std::filesystem::create_directories(output);
		// 保存した落下設定で最初の着水を待ち、波が広がってから比較する。
		surface->StartRuntime();
		splash->StartRuntime();
		scene->FindGameObject("BloodDrip")->GetComponent<GravityDropEmitter>()->StartRuntime();
		for (int frame = 0; frame < 5 * 60 && surface->GetActiveRippleCount() == 0; ++frame)
		{
			StepRuntime(*scene, 1.0f / 60.0f);
		}
		Require(surface->GetActiveRippleCount() > 0, "Saved title scene produces an impact");
		for (int frame = 0; frame < 9; ++frame) StepRuntime(*scene, 1.0f / 60.0f);
		const std::vector<uint8_t> normal = Capture(renderer, *scene, *camera, output / "title.png");
		TestWindowVisibility(renderer, *scene, *camera, normal);
		const ShadowRenderer* shadows = Renderer::GetShadowRenderer();
		Require(shadows->GetPassCount() == 1, "One spotlight shadow pass");
		renderer.GetViewFilter().Hide(warden);
		const std::vector<uint8_t> hidden = Capture(renderer, *scene, *camera);
		renderer.GetViewFilter().Clear();
		skeletal->SetEnabled(false);
		const std::vector<uint8_t> noShadow = Capture(renderer, *scene, *camera, output / "title_without_warden.png");
		skeletal->SetEnabled(true);

		const std::size_t bodyPixels = CountChangedPixels(normal, hidden);
		const std::size_t shadowPixels = CountChangedPixels(hidden, noShadow);
		const nlohmann::json settings = surface->SaveComponent();
		nlohmann::json stillSettings = settings;
		stillSettings["Amplitude"] = 0.0f;
		surface->LoadComponent(stillSettings);
		const std::vector<uint8_t> stillSurface = Capture(renderer, *scene, *camera);
		surface->LoadComponent(settings);
		const std::size_t ripplePixels = CountChangedPixels(normal, stillSurface);
		std::cout << "Visible body pixels: " << bodyPixels << ", shadow pixels: " << shadowPixels
			<< ", ripple highlight pixels: " << ripplePixels << '\n';

		const Vector3 hem = curtain->GetSimulation().GetParticles().back().position;
		CurtainRenderer* leftCurtain = scene->FindGameObject("TitleCurtainLeft")->GetComponent<CurtainRenderer>();
		Require(leftCurtain && leftCurtain->GetSimulation().IsBuilt(), "Left curtain simulation is initialized");
		const Vector3 leftHem = leftCurtain->GetSimulation().GetParticles().back().position;
		Animator* animator = warden->GetComponent<Animator>();
		const float before = animator->GetAnimationTime();
		for (int frame = 0; frame < 18; ++frame)
		{
			StepRuntime(*scene, 1.0f / 60.0f);
		}
		Capture(renderer, *scene, *camera, output / "title_later.png");
		Require(Vector3::Distance(hem, curtain->GetSimulation().GetParticles().back().position) > 0.001f, "Curtain moves");
		Require(Vector3::Distance(leftHem, leftCurtain->GetSimulation().GetParticles().back().position) > 0.001f, "Left curtain moves");
		Require(animator->GetAnimationTime() != before, "Warden idle playback");
		Require(ripplePixels > 100, "Ripples visibly change liquid lighting");
		Require(bodyPixels == 0 && shadowPixels > 200, "Shadow is visible and the Warden stays out of view");
		MeasureTitle(renderer, *scene);
		// 縦横比が異なる描画先でも、ボタンの入力判定と画像描画に共通の矩形が画面内に収まることを確かめる。
		for (const Vector2 viewport : { Vector2(1592, 898), Vector2(1280, 720), Vector2(800, 600) })
		{
			for (const char* name : { "TitleLogo", "StartButton", "ExitButton", "TitleSelectionArrow" })
			{
				GameObject* object = scene->FindGameObject(name);
				Require(object && object->GetRectTransform(), "Title UI has a layout rectangle");
				const UIRect rect = object->GetRectTransform()->ResolveRect(viewport.x, viewport.y);
				const UIRect design = object->GetRectTransform()->ResolveRect(Width, Height);
				const float scale = (std::min)(viewport.x / Width, viewport.y / Height);
				Require(rect.left > 0 && rect.top > 0 && rect.left + rect.width <= viewport.x &&
					rect.top + rect.height <= viewport.y, "Title UI fits inside the client area");
				Require(std::abs(rect.width - design.width * scale) < 0.01f &&
					std::abs(rect.height - design.height * scale) < 0.01f, "Title UI scales uniformly");
			}
		}
		Require(SUCCEEDED(renderer.ResizeWindow(1592, 898)), "Resize title to the reported client area");
		Capture(renderer, *scene, *camera, output / "title_1592x898.png");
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
