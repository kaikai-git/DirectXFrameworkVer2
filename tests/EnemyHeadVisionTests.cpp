#include "Component/Enemy/EnemyAnimator.h"
#include "Component/Enemy/EnemyVision.h"
#include "Asset/AssetRegistry.h"
#include "ComponentFactory.h"
#include "GameObject.h"
#include "Renderer.h"
#include "SceneManager.h"
#include "SkeletalMeshRenderer.h"
#include "Animation/Animator.h"
#include "SoundDataBase.h"
#include "Transform.h"
#include "EngineTestSupport.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>
#include "RuntimeTestSupport.h"

using namespace DirectX::SimpleMath;

namespace
{
	/**
	 * @brief 水平な2方向のなす角を度で求める
	 * @param from 基準の方向
	 * @param to 比べる方向
	 * @return 0～180度の角度
	 */
	float HorizontalAngleDegrees(Vector3 from, Vector3 to)
	{
		from.y = 0.0f;
		to.y = 0.0f;
		from.Normalize();
		to.Normalize();
		// 誤差で1をわずかに超えるとacosが不正値を返すため、定義域へ収める。
		return DirectX::XMConvertToDegrees(std::acos(std::clamp(from.Dot(to), -1.0f, 1.0f)));
	}

	/**
	 * @brief AlphaSceneの敵で、視覚が体の正面ではなく首を回した後の顔の向きで判定されることを確かめる
	 *
	 * 周りに何も無い場所へ敵とプレイヤーを移し、体の視野角の外・首を回せば届く角度にプレイヤーを置く。
	 * 首を回す前は見えず、首をプレイヤーへ向けた後は見えることで、視野の向きが顔に従っていることを確かめる。
	 */
	void TestVisionFollowsHead()
	{
		auto& manager = SceneManager::GetInstance();
		manager.RequestChangeScene(SceneName::AlphaScene);
		manager.ApplyPendingChanges();
		Scene* scene = manager.GetCurrentScene();
		Require(scene != nullptr, "AlphaScene must load");
		scene->StartEditor();
		manager.RequestEnterPlayMode();
		manager.ApplyPendingChanges();
		StepRuntime(scene, 0.0f);
		StepRuntime(scene, 0.0f);

		GameObject* enemy = scene->FindGameObject("Enemy");
		Require(enemy != nullptr, "AlphaScene must contain the enemy");
		auto* meshRenderer = enemy->GetComponent<SkeletalMeshRenderer>();
		auto* animator = enemy->GetComponent<EnemyAnimator>();
		auto* vision = enemy->GetComponent<EnemyVision>();
		Require(meshRenderer && animator && vision, "Enemy must have its skeletal mesh, animator and vision");
		GameObject* player = scene->FindGameObjectWithTag(Tag::Player);
		Require(player != nullptr, "AlphaScene must contain the player");

		Vector3 headPosition;
		Vector3 headForward;
		Require(animator->TryGetHeadPose(headPosition, headForward), "Scene LateUpdate must publish the first head pose before drawing");

		// 家の壁や家具に視線を遮られないよう、ステージから離れた何も無い場所で確かめる。
		Transform* enemyTransform = enemy->GetTransform();
		const Vector3 enemyPosition(0.0f, -1000.0f, 0.0f);
		enemyTransform->SetWorldPosition(enemyPosition);
		Vector3 bodyForward = enemyTransform->GetForward();
		bodyForward.y = 0.0f;
		bodyForward.Normalize();

		// 視野角109度の半分（54.5度）より外で、首の可動範囲70度で届く75度の方向に置く。
		constexpr float PlayerAngleDegrees = 75.0f;
		const Vector3 toPlayer = Vector3::TransformNormal(
			bodyForward, Matrix::CreateRotationY(DirectX::XMConvertToRadians(PlayerAngleDegrees)));
		const Vector3 playerPosition = enemyPosition + toPlayer * 15.0f;
		player->GetTransform()->SetWorldPosition(playerPosition);

		constexpr UINT Width = 320;
		constexpr UINT Height = 180;
		HWND window = CreateWindowExW(0, L"STATIC", L"Enemy head vision test", WS_OVERLAPPEDWINDOW, 0, 0, Width, Height, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
		Require(window != nullptr, "Hidden window");
		Renderer renderer;
		Require(SUCCEEDED(renderer.InitWindow(Width, Height, window)), "Window renderer");

		// 首を回していない姿勢で、プレイヤーを体の視野の外に置いて視覚を確かめる。
		auto* playback = meshRenderer->GetOwner()->GetComponent<Animator>();
		StepRuntime(playback, 0.0f);
		playback->LateUpdateRuntime(1.0f / 60.0f);
		meshRenderer->Draw(&renderer);
		Require(animator->TryGetHeadPose(headPosition, headForward), "Head pose must exist after skinning");
		std::cout << "Head height above feet: " << (headPosition.y - enemyPosition.y)
			<< ", head yaw from body: " << HorizontalAngleDegrees(bodyForward, headForward) << " degrees\n";
		StepRuntime(vision, 0.0f);
		Require(!vision->CanSeeTarget(), "Player outside the face's view angle must not be seen");

		// 描画後に体が移動しても、頭の位置は前回の姿勢のまま取り残されず体と一緒に動く。
		const Vector3 shift(5.0f, 0.0f, 0.0f);
		const Vector3 headBeforeShift = headPosition;
		enemyTransform->SetWorldPosition(enemyPosition + shift);
		Require(animator->TryGetHeadPose(headPosition, headForward), "Head pose must stay available after moving");
		Require((headPosition - (headBeforeShift + shift)).Length() < 0.01f, "Head position must follow the current transform");
		EnemyVision::EyePose view;
		Require(vision->TryGetEyePose(view, true) && (view.position - headBeforeShift).Length() < 0.01f,
			"Enemy View must use the evaluated placement when the transform changes between passes");
		enemyTransform->SetWorldPosition(enemyPosition);

		// 首をプレイヤーへ向けると、顔の向きが可動範囲の端まで回り、同じ位置のプレイヤーが視野に入る。
		StepRuntime(meshRenderer->GetOwner()->GetComponent<Animator>(), 0.0f);
		meshRenderer->SetLookAt(playerPosition + Vector3::UnitY * 10.0f, 1.0f, SkeletalMeshRenderer::LookAtSettings{});
		playback->LateUpdateRuntime(1.0f / 60.0f);
		Require(animator->TryGetHeadPose(headPosition, headForward), "Turned head must be available before drawing");
		Require(vision->TryGetEyePose(view, true) && HorizontalAngleDegrees(view.forward, headForward) < 0.1f,
			"Enemy View must use the head turned in this frame");
		const float turnedYaw = HorizontalAngleDegrees(bodyForward, headForward);
		std::cout << "Turned head yaw from body: " << turnedYaw << " degrees\n";
		Require(std::fabs(turnedYaw - 70.0f) < 2.0f, "Head must turn to its yaw limit toward the player");
		StepRuntime(vision, 0.0f);
		Require(vision->CanSeeTarget(), "Player in front of the turned face must be seen");

		renderer.UninitWindow();
		DestroyWindow(window);
		manager.RequestStopPlayMode();
		manager.ApplyPendingChanges();
	}
}

/** @brief 敵の視覚が首の向きに従うことを検証する */
int main()
{
	const auto projectDir = std::filesystem::current_path();
	auto& manager = SceneManager::GetInstance();
	try
	{
		Require(SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)), "COM initialization");
		Require(SUCCEEDED(Renderer::InitDevice()), "D3D initialization failed");
		ComponentFactory::RegisterComponents();
		AssetRegistry::GetInstance().Init(projectDir / "assets");
		SoundDataBase::GetInstance().Init(projectDir / "assets/Sound/SoundDatabase.json");

		TestVisionFollowsHead();

		manager.Uninit();
		std::cout << "PASS: head pose availability, head following the transform, vision following the turned head\n";
		std::cout.flush();
		std::_Exit(0);
	}
	catch (const std::exception& error)
	{
		std::filesystem::current_path(projectDir);
		std::cerr << "FAIL: " << error.what() << '\n';
		std::cerr.flush();
		// シーンを残したまま静的オブジェクトの破棄へ進むとプロセスが終了しない場合があるため、ここで終える。
		std::_Exit(1);
	}
}
