#include "Component/Enemy/EnemyAnimator.h"
#include "Component/Enemy/EnemyVision.h"
#include "Asset/AssetRegistry.h"
#include "ComponentFactory.h"
#include "GameObject.h"
#include "Renderer.h"
#include "SceneManager.h"
#include "SkeletalMeshRenderer.h"
#include "Animation/Animator.h"
#include "Animation/LookAtIK.h"
#include "System/Animation/HumanoidRig.h"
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
	 * @brief AlphaScene の敵で、顔向け後の頭の向きと視野を検証する
	 * @details
	 * - 敵とプレイヤーを遮蔽物のない位置に移し、頭の姿勢に従って視野の範囲が変わることを確かめる。
	 * - 描画用の目の位置、視野の境界、Pause 中と目標を受け取らないフレームの頭の向きを比較する。
	 * - 首の割り当てを外した場合と、頭を特定できない場合のボーンのトランスフォームを比較する。
	 */
	void TestVisionFollowsHead()
	{
		SceneManager& manager = SceneManager::GetInstance();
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
		SkeletalMeshRenderer* meshRenderer = enemy->GetComponent<SkeletalMeshRenderer>();
		EnemyAnimator* animator = enemy->GetComponent<EnemyAnimator>();
		EnemyVision* vision = enemy->GetComponent<EnemyVision>();
		LookAtIK* lookAt = enemy->GetComponent<LookAtIK>();
		Require(meshRenderer && animator && vision && lookAt, "Enemy must have its skeletal mesh, animator, vision and LookAtIK");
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

		// 体の視野半角54.5度の外側にプレイヤーを置き、顔を70度回すと視野に入ることを確かめる。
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
		Animator* playback = meshRenderer->GetOwner()->GetComponent<Animator>();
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
		lookAt->SetTarget(playerPosition + Vector3::UnitY * 10.0f, 1.0f);
		playback->LateUpdateRuntime(1.0f / 60.0f);
		Require(animator->TryGetHeadPose(headPosition, headForward), "Turned head must be available before drawing");
		Require(vision->TryGetEyePose(view, true) && HorizontalAngleDegrees(view.forward, headForward) < 0.1f,
			"Enemy View must use the head turned in this frame");
		const float turnedYaw = HorizontalAngleDegrees(bodyForward, headForward);
		std::cout << "Turned head yaw from body: " << turnedYaw << " degrees\n";
		Require(std::fabs(turnedYaw - 70.0f) < 2.0f, "Head must turn to its yaw limit toward the player");
		StepRuntime(vision, 0.0f);
		Require(vision->CanSeeTarget(), "Player in front of the turned face must be seen");

		// 視野の境目は、顔の水平な正面から視野角の半分だけ離れた位置にある。
		const float halfViewAngle = vision->GetViewAngle() * 0.5f;
		const auto pointAtAngle = [&view](float degrees)
		{
			return view.position + Vector3::TransformNormal(
				view.forward, Matrix::CreateRotationY(DirectX::XMConvertToRadians(degrees))) * 15.0f;
		};
		Require(vision->IsPointInsideVision(view, pointAtAngle(halfViewAngle - 0.1f)), "Point just inside the turned view");
		Require(!vision->IsPointInsideVision(view, pointAtAngle(halfViewAngle + 0.1f)), "Point just outside the turned view");

		playback->LateUpdateEditor(0.0f);
		Require(animator->TryGetHeadPose(headPosition, headForward) &&
			std::fabs(HorizontalAngleDegrees(bodyForward, headForward) - turnedYaw) < 0.1f,
			"Pause must preserve the last look target");

		StepRuntime(playback, 0.0f);
		playback->LateUpdateRuntime(1.0f / 60.0f);
		Require(animator->TryGetHeadPose(headPosition, headForward) &&
			HorizontalAngleDegrees(bodyForward, headForward) < turnedYaw - 20.0f,
			"A runtime frame without a look target must use the clip pose");

		const SkeletalMesh* mesh = meshRenderer->GetMesh();
		const std::vector<Matrix>* clipPose = playback->GetFinalPose();
		Require(mesh && clipPose, "Model pose for checking optional neck");
		const int headIndex = mesh->FindNodeIndex("head");
		const int neckIndex = mesh->FindNodeIndex("neck");
		Require(headIndex >= 0 && neckIndex >= 0, "Head and neck in the test model");
		HumanoidRig headOnly;
		headOnly.SetNodeName(HumanBone::Head, "head");
		std::vector<Matrix> nodePose = *clipPose;
		PoseModifierContext context{nodePose, *mesh, &headOnly, playback->GetPoseRenderWorldMatrix(), 1.0f / 60.0f, true};

		// 首の役割だけを外した対応表で、首を動かさずに頭を回せることを確かめる。
		lookAt->SetTarget(playerPosition + Vector3::UnitY * 10.0f, 1.0f);
		lookAt->ModifyPose(context);
		Require(nodePose[neckIndex] == (*clipPose)[neckIndex], "Head-only rig must leave the neck unchanged");
		Require(nodePose[headIndex] != (*clipPose)[headIndex], "Head-only rig must still turn the head");

		// 頭の割り当てが見つからない場合は、補正を掛けずにクリップの姿勢を保つ。
		nodePose = *clipPose;
		context.rig = nullptr;
		lookAt->SetTarget(playerPosition + Vector3::UnitY * 10.0f, 1.0f);
		lookAt->ModifyPose(context);
		Require(nodePose == *clipPose, "Missing head must leave the clip pose unchanged");

		renderer.UninitWindow();
		DestroyWindow(window);
		manager.RequestStopPlayMode();
		manager.ApplyPendingChanges();
	}
}

/** @brief 敵の視覚が首の向きに従うことを検証する */
int main()
{
	const std::filesystem::path projectDir = std::filesystem::current_path();
	SceneManager& manager = SceneManager::GetInstance();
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
