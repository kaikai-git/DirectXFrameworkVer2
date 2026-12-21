#include "Asset/AssetRegistry.h"
#include "Component/Player/PlayerAnimator.h"
#include "Component/Player/PlayerMover.h"
#include "CapsuleCollider.h"
#include "GameObject.h"
#include "RenderTestSupport.h"
#include "ResourceManager.h"
#include "SkeletalMeshRenderer.h"
#include "Animation/Animator.h"
#include "Transform.h"
#include "ComponentFactory.h"
#include "Camera/FirstPersonCamera.h"
#include "EngineTestSupport.h"
#include "InputAction.h"
#include <ScreenGrab.h>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <wincodec.h>
#include "RuntimeTestSupport.h"

using namespace DirectX::SimpleMath;

namespace
{
	DirectX::XMFLOAT2 moveInput{};
	bool dashHeld = false;
	bool squatTriggered = false;
	constexpr UINT Width = 512;
	constexpr UINT Height = 512;

	/** @brief 実アセットの全クリップをCPUスキニングし、座標系・縮尺・ループ内の変形を検証する */
	void CheckClips()
	{
		AssetRegistry& registry = AssetRegistry::GetInstance();
		const std::string path = registry.GetModelPath("Captive_Mesh");
		std::shared_ptr<SkeletalMesh> mesh = ResourceManager::LoadSkeletalMesh(path, std::filesystem::path(path).parent_path().generic_string());
		Require(mesh && mesh->GetVertices().size() >= 2700 && mesh->GetVertices().size() <= 3300, "Imported vertex budget");
		Require(mesh->FindNodeIndex("Head") >= 0 && mesh->FindNodeIndex("Hand.L") >= 0, "Shared skeleton");
		for (const char* name : { "Idle", "Walk", "Run", "CrouchIdle", "CrouchWalk", "Lower" })
		{
			std::shared_ptr<const AnimationClip> clip = ResourceManager::LoadAnimation(registry.GetAnimationPath(std::string("Captive_") + name + "_v01"));
			Require(clip && clip->IsValid(), name);
			std::vector<Vertex3D> first, pose;
			mesh->BuildSkinnedVertices(clip.get(), 0.0f, first);
			float largestMotion = 0.0f;
			// 接地脚が入れ替わる両半周期を調べ、静止した書き出しや軸変換の欠落も検出する。
			for (int sample = 1; sample < 16; ++sample)
			{
				mesh->BuildSkinnedVertices(clip.get(), static_cast<float>(clip->GetDurationSeconds() * sample / 16.0), pose);
				float top = -10.0f, bottom = 10.0f;
				for (size_t i = 0; i < pose.size(); ++i)
				{
					const Vector3& p = pose[i].position;
					Require(std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z), "Finite skin");
					top = (std::max)(top, p.y);
					bottom = (std::min)(bottom, p.y);
					largestMotion = (std::max)(largestMotion, (p - first[i].position).Length());
				}
				Require(top > 0.85f && top < 1.86f && bottom > -0.055f && bottom < 0.12f, std::string("Height and ground: ") + name);
				if (std::string_view(name).starts_with("Crouch")) Require(top < 1.13f, "Crouch is low");
			}
			Require(largestMotion > 0.001f, std::string("Animated: ") + name);
		}
	}

	struct ViewSample
	{
		UINT64 triangles;
		UINT64 samples;
	};

	/**
	 * @brief GPUに届いた三角形と深度を通過したサンプルを実描画から数える
	 * @param render 計測対象の描画
	 * @return 描画された三角形数と可視サンプル数
	 */
	template <typename Draw>
	ViewSample Measure(Draw render)
	{
		ID3D11DeviceContext* ctx = Renderer::GetDeviceContext();
		ID3D11Device* device = Renderer::GetDevice();
		D3D11_QUERY_DESC desc{ D3D11_QUERY_PIPELINE_STATISTICS, 0 };
		ComPtr<ID3D11Query> stats, visible;
		Require(SUCCEEDED(device->CreateQuery(&desc, stats.GetAddressOf())), "Pipeline query");
		desc.Query = D3D11_QUERY_OCCLUSION;
		Require(SUCCEEDED(device->CreateQuery(&desc, visible.GetAddressOf())), "Visibility query");
		ctx->Begin(stats.Get()); ctx->Begin(visible.Get());
		render();
		ctx->End(visible.Get()); ctx->End(stats.Get());
		ctx->Flush();
		D3D11_QUERY_DATA_PIPELINE_STATISTICS counts{};
		UINT64 samples = 0;
		// 描画をキューへ積んだ直後は集計が終わっていないため、GPUの完了を待つ。
		HRESULT hr;
		do { hr = ctx->GetData(stats.Get(), &counts, sizeof(counts), 0); } while (hr == S_FALSE);
		Require(hr == S_OK, "Pipeline result");
		do { hr = ctx->GetData(visible.Get(), &samples, sizeof(samples), 0); } while (hr == S_FALSE);
		Require(hr == S_OK, "Visibility result");
		return { counts.IAPrimitives, samples };
	}

	/**
	 * @brief 移動入力からカメラとモデルが同じプレイヤーを追従し、姿勢・歩幅の変更が実際のクリップに届くことを確かめる
	 * @param projectDir エンジンのアセットを含むディレクトリ
	 */
	void CheckMovement(const std::filesystem::path& projectDir)
	{
		ComponentFactory::RegisterComponents();
		Scene* scene = OpenEmptyScene(projectDir, projectDir.parent_path() / "x64/PlayerBodyTests/fixture", SceneName::DebugScene);
		GameObject* player = GameObject::Instantiate("Player");
		// FirstPersonCameraはタグでプレイヤーを探す。タグの設定関数は無いため、シーン読込と同じ経路で名前とレイヤーを保ったまま設定する。
		player->LoadGameObject({ {"Name", player->GetName()}, {"Layer", static_cast<int>(player->GetLayer())}, {"Tag", static_cast<int>(Tag::Player)} });
		player->AddComponent<CapsuleCollider>()->LoadComponent({
			{"Center", {{"x",0.0f},{"y",2.5f},{"z",0.0f}}}, {"Height",29.3f}, {"Radius",3.2f}});
		GameObject* camera = GameObject::Instantiate("Camera");
		camera->GetTransform()->SetParent(player->GetTransform(), false);
		camera->AddComponent<FirstPersonCamera>();
		PlayerMover* mover = player->AddComponent<PlayerMover>();
		mover->LoadComponent({{"PlayerCamera",camera->GetUUID()}, {"standingHeight",12.0f}, {"squatHeight",0.0f}});
		// 本番のシーンと同じく、全身の描画とモーション制御を別のComponentとして組み合わせる。
		Animator* playback = player->AddComponent<Animator>();
		player->AddComponent<SkeletalMeshRenderer>(0, "Captive_Mesh");
		player->AddComponent<PlayerAnimator>();
		scene->StartRuntime();
		constexpr float FrameTime = 1.0f / 60.0f;
		// 各入力変更後に本番と同じ順に更新し、再生コンポーネントに設定されたクリップのキーを検査する。
		const auto step = [&](const char* expected)
		{
			StepRuntime(player, FrameTime);
			squatTriggered = false;
			Require(player->GetComponent<Animator>()->SaveComponent().at("AnimationPass") == std::string("Captive_") + expected + "_v01", expected);
		};
		step("Idle");
		moveInput = {0.0f,1.0f};
		step("Walk");
		const float walkTime = playback->GetAnimationTime();
		step("Walk");
		Require(playback->GetAnimationTime() > walkTime, "Distance advances stride");
		dashHeld = true;
		step("Run");
		dashHeld = false;
		squatTriggered = true;
		step("Lower");
		// しゃがみは0.3秒の遷移中もカメラと同じ親で移動し続ける。
		for (int frame = 0; frame < 24; ++frame) StepRuntime(player, FrameTime);
		step("CrouchWalk");
		moveInput = {};
		step("CrouchIdle");
		Require(camera->GetTransform()->GetLocalPosition().y == 0.0f, "Crouch eye height");
		squatTriggered = true;
		step("Lower");
		for (int frame = 0; frame < 24; ++frame) StepRuntime(player, FrameTime);
		step("Idle");
		const Vector3 offset = camera->GetTransform()->GetWorldPosition() - player->GetTransform()->GetWorldPosition();
		Require((offset - Vector3(0, 12, 0)).Length() < .001f, "Camera follows player without animation bob");
		SceneManager::GetInstance().Uninit();
	}

	/** @brief AlphaSceneのカプセル・移動設定で、一人称・外部視点・影の実描画を比較する */
	void CheckPasses()
	{
		nlohmann::json scene;
		std::ifstream("Json/AlphaScene.json") >> scene;
		GameObject player;
		CapsuleCollider* capsule = player.AddComponent<CapsuleCollider>();
		PlayerMover* mover = player.AddComponent<PlayerMover>();
		player.AddComponent<Animator>();
		SkeletalMeshRenderer* body = player.AddComponent<SkeletalMeshRenderer>();
		PlayerAnimator* animator = player.AddComponent<PlayerAnimator>();
		bool configuredBody = false;
		bool configuredAnimator = false;
		for (const nlohmann::json& object : scene.at("Objects"))
		{
			if (object.at("Name") != "Player") continue;
			bool loadedCapsule = false;
			for (const nlohmann::json& component : object.at("Components"))
			{
				if (component.at("Type") == "CapsuleCollider" && !loadedCapsule)
				{
					capsule->LoadComponent(component);
					loadedCapsule = true;
				}
				if (component.at("Type") == "Animator") player.GetComponent<Animator>()->LoadComponent(component);
				if (component.at("Type") == "PlayerMover") mover->LoadComponent(component);
				if (component.at("Type") == "SkeletalMeshRenderer")
				{
					body->LoadComponent(component);
					configuredBody = true;
				}
				if (component.at("Type") == "PlayerAnimator")
				{
					animator->LoadComponent(component);
					configuredAnimator = true;
				}
			}
		}
		Require(configuredBody && configuredAnimator, "Playable scene includes body");
		animator->StartRuntime();
		// 体の配置を決めてからLateUpdateを呼び、そのフレームで描画する姿勢を確定する。
		StepRuntime(animator, 1.0f / 60.0f);
		player.LateUpdateRuntime();
		HWND window = CreateWindowExW(0, L"STATIC", L"Player body test", WS_OVERLAPPEDWINDOW,
			0, 0, Width, Height, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
		Renderer renderer;
		Require(window && SUCCEEDED(renderer.InitWindow(Width, Height, window)), "Hidden render target");
		const Vector3 eye(0, mover->GetStandingHeight(), 0);
		// 実カメラと同じ近面と画角で、足元を向いたときの可視面積を調べる。
		Matrix view = DirectX::XMMatrixLookAtLH(eye, eye + Vector3(0, -1, .1f), Vector3::UnitY);
		Matrix projection = DirectX::XMMatrixPerspectiveFovLH(DirectX::XM_PIDIV4, 1, 1, 1000);
		LightConstantBuffer light{};
		light.ambientColor = Vector3::One;
		const auto drawView = [&]()
		{
			renderer.BeginScenePass(); renderer.SetViewMatrix(&view); renderer.SetProjectionMatrix(&projection);
			renderer.SetLightData(light);
			return Measure([&]() { body->Draw(&renderer); });
		};
		const ViewSample down = drawView();
		Require(down.triangles > 0 && down.samples > 1000, "Body visible when looking down");
		const std::filesystem::path dir = std::filesystem::absolute("../x64/PlayerBodyTests");
		Require(SUCCEEDED(DirectX::SaveWICTextureToFile(Renderer::GetDeviceContext(), GetBoundTarget().Get(),
			GUID_ContainerFormatPng, (dir / "first_person_down.png").c_str())), "First-person capture");
		view = DirectX::XMMatrixLookAtLH(eye, eye + Vector3::UnitZ, Vector3::UnitY);
		Require(drawView().samples == 0, "Unobstructed forward view");
		// 頭部は影だけを落とす設定なので、ゲームビューとシーンビューを区別せず、外から見ても通常描画には含めない。
		view = DirectX::XMMatrixLookAtLH(Vector3(0, 1, 45), Vector3(0, 1, 0), Vector3::UnitY);
		const ViewSample exterior = drawView();
		Require(exterior.triangles == down.triangles && exterior.samples > 1000, "Head omitted from every view");
		ShadowRenderer& shadow = *Renderer::GetShadowRenderer();
		ShadowFrameData frame{}; frame.spotCount = 1;
		// 横から全身を収め、同じ姿勢が影マップの上端付近（頭の高さ）にも書かれることを確認する。
		frame.spots[0].lightViewProjection = view * Matrix(DirectX::XMMatrixOrthographicLH(36, 36, 1, 100));
		shadow.BeginFrame(frame);
		Require(shadow.BeginSpotPass(0, frame.spots[0]), "Shadow pass");
		const ViewSample cast = Measure([&]() { body->DrawShadow(shadow); });
		shadow.EndPass();
		Require(cast.triangles > exterior.triangles && cast.samples > 1000, "Shadow includes the head");
		ComPtr<ID3D11Resource> resource;
		shadow.GetShadowMapSRV()->GetResource(resource.GetAddressOf());
		ComPtr<ID3D11Texture2D> texture;
		Require(SUCCEEDED(resource.As(&texture)), "Depth texture");
		const UINT size = shadow.GetResolution();
		UINT headPixels = 0;
		ForEachReadbackRow(texture.Get(), [&](UINT y, const uint8_t* row)
		{
			// この投影の上から12～18%は頭頂から眉の高さに対応し、胴体だけでは深度が書かれない。
			if (y < size * .12f || y > size * .18f) return;
			const float* depth = reinterpret_cast<const float*>(row);
			for (UINT x = size * 2 / 5; x < size * 3 / 5; ++x)
				if (depth[x] < 1.0f) ++headPixels;
		});
		Require(headPixels > 5, "Head silhouette writes shadow depth");
		std::cout << "GPU first-person/exterior/shadow triangles: " << down.triangles << "/" << exterior.triangles << "/" << cast.triangles
			<< ", down samples: " << down.samples << ", head depth pixels: " << headPixels << '\n';
		renderer.UninitWindow(); DestroyWindow(window);
	}
}

// 移動・衝突・アニメーションは実装をそのまま使い、OSから届く入力だけを一定にする。
ActionMap InputAction::sCurrentActionMap = ActionMap::Player;
bool InputAction::sIsEnabled = true;
void InputAction::Init(InputSystem*) {}
void InputAction::Bind(Action, const Binding&) {}
void InputAction::ChangeActionMap(ActionMap actionMap) { sCurrentActionMap = actionMap; }
bool InputAction::Triggered(Action action) { return action == Action::Squat && squatTriggered; }
bool InputAction::Pressed(Action action) { return action == Action::Dash && dashHeld; }
bool InputAction::Released(Action) { return false; }
float InputAction::GetAxis(Action) { return 0.0f; }
DirectX::XMFLOAT2 InputAction::GetVector2(Action action) { return action == Action::Move ? moveInput : DirectX::XMFLOAT2{}; }

/** @brief プレイヤーFBXと描画パスを実デバイスで検証する
 * @return すべての検査に成功した場合は0
 */
int main()
{
	try
	{
		Require(SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)) && SUCCEEDED(Renderer::InitDevice()), "Device initialization");
		AssetRegistry::GetInstance().Init("assets");
		CheckClips();
		CheckPasses();
		CheckMovement(std::filesystem::current_path());
		std::cout << "PlayerBodyTests PASS\n";
		return 0;
	}
	catch (const std::exception& e)
	{
		std::cerr << "PlayerBodyTests FAIL: " << e.what() << '\n';
		return 1;
	}
}
