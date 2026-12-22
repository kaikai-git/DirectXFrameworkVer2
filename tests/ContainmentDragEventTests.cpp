#include "Debugger.h"
#include "Game.h"
#include "Renderer.h"
#include "ResourceManager.h"
#include "SceneManager.h"
#include "TestSupport.h"
#include "WindowManager.h"
#include <crtdbg.h>
#include <iostream>

#include "Scene.h"
#include "SoundManager.h"
#include "Transform.h"
#include "Component/Animation/Animator.h"
#include "Component/Animation/LimbIK.h"
#include "Component/GameFlow/ContainmentDragEvent.h"
#include "Player/PlayerMover.h"
#include "FirstPersonCamera.h"
#include "System/GameLoop/GameTime.h"
#include "System/Animation/HumanoidRig.h"

/**
 * @brief 演出用モデルの保存済みリグを使って指定部位の姿勢を調べる
 * @param animator 検証する人物のアニメーター
 * @param role 位置を確認するボーンの役割
 * @param world 評価済みボーンのワールド行列の格納先
 * @return 役割に対応するボーンの姿勢を取得できた場合は true
 * @details
 * - リグがない場合は姿勢を取得せずに終了する
 * - 役割に割り当てられたノードのワールド行列を取得する
 */
static bool TryGetBoneWorld(Animator* animator, HumanBone role, DirectX::SimpleMath::Matrix& world)
{
	if (!animator) return false;
	const std::shared_ptr<const HumanoidRig> rig = animator->GetHumanoidRig();
	if (!rig) return false;
	const std::string* name = rig->FindNodeName(role);
	return name && animator->TryGetNodeWorldMatrix(*name, world);
}

/**
 * @brief AlphaSceneの実データで監禁部屋の演出を確認する
 * @param scene Play開始直後のシーン
 * @details
 * - 起床後の操作状態を再現し、範囲外では人物が表示されないことを確認する
 * - 廊下への進入時に女性の切り替えと悲鳴、視線と扉、操作状態を確認する
 * - 演出終了時の復元、シンク上のポーズと再進入時の動作を確認する
 */
static void CheckDrag(Scene& scene)
{
	GameObject* player = scene.FindGameObject("Player");
	GameObject* camera = scene.FindGameObject("Camera0");
	GameObject* trigger = scene.FindGameObject("ContainmentDragTrigger");
	GameObject* warden = scene.FindGameObject("DragWarden");
	GameObject* woman = scene.FindGameObject("DraggedWoman");
	GameObject* huddled = scene.FindGameObject("HuddledWoman");
	GameObject* body = scene.FindGameObject("KitchenSinkBody");
	GameObject* sink = scene.FindGameObject("KitchenSink");
	SoundManager& sound = SoundManager::GetInstance();
	// テスト中に悲鳴が聞こえないよう、このプロセスの効果音だけを消音して再生状態を調べる。
	sound.SetSEVolume(0.0f);
	GameObject* enemy = scene.FindGameObject("Enemy");
	GameObject* door = scene.FindGameObject("ContainmentSecurityDoor");
	Require(player && camera && trigger && warden && woman && enemy && door, "AlphaScene actors");
	PlayerMover* mover = player->GetComponent<PlayerMover>();
	FirstPersonCamera* look = camera->GetComponent<FirstPersonCamera>();
	ContainmentDragEvent* event = trigger->GetComponent<ContainmentDragEvent>();
	Require(mover && look && event, "Event registration");
	mover->SetEnabled(true);
	look->SetEnabled(true);
	player->GetTransform()->SetLocalRotation(0, 90, 0);
	camera->GetTransform()->SetLocalRotation(0, 0, 0);
	Time::BeginFrame(0.05f);
	event->UpdateRuntime();
	Require(!warden->IsActive() && !woman->IsActive() && mover->IsEnabled(), "Outside trigger");
	Require(huddled && huddled->IsActive() && !huddled->IsDestroyed(), "Woman waiting in cell");
	Require(body && sink && !body->IsActive() && !sound.IsSEPlaying(SELabel::WomanShut, trigger), "Before event");
	huddled->StartRuntime();
	huddled->UpdateRuntime();
	huddled->LateUpdateRuntime();
	DirectX::SimpleMath::Matrix head;
	Animator* animator = huddled->GetComponent<Animator>();
	Require(TryGetBoneWorld(animator, HumanBone::Head, head), "Huddled pose");
	player->GetTransform()->SetWorldPosition({162, 1.9f, 22});
	float maxDistance = 0.0f;
	DirectX::SimpleMath::Vector3 focusDirection;
	for (int i = 0; i < 62; ++i)
	{
		Time::BeginFrame(0.05f);
		event->UpdateRuntime();
		if (i == 0)
		{
			Require(warden->IsActive() && woman->IsActive() && !enemy->IsActive(), "Event activation");
			Require(!huddled->IsActive() && huddled->IsDestroyed(), "Remove waiting woman on activation");
			Require(sound.IsSEPlaying(SELabel::WomanShut, trigger), "Play MP3 on entry");
			sound.StopSE(SELabel::WomanShut, trigger);
			Require(!mover->IsEnabled() && !look->IsEnabled(), "Lock input");
		}
		for (GameObject* actor : {warden, woman})
		{
			actor->StartRuntime();
			actor->UpdateRuntime();
			actor->LateUpdateRuntime();
		}
		if (i == 19)
		{
			focusDirection = camera->GetTransform()->GetForward();
			Require(focusDirection.z > 0.9f, "Camera direction");
			Require(door->GetTransform()->GetLocalPosition().z < -4, "Door open");
			Require(warden->GetTransform()->GetWorldPosition().x < 170, "Hall crossing");
		}
		if (i < 59) Require(!body->IsActive(), "Sink must stay empty until completion");
		// 終了直前の逆回転と操作復帰時の視線の跳ねを、注視中の向きとの差で検出する。
		if (i >= 50) Require((camera->GetTransform()->GetForward() - focusDirection).Length() < 0.001f, "Keep focus");
		// 扉を通る前から角の向こうに隠れるまで、手先と足首の位置で接触を確認する。
		if (i >= 5 && i < 54)
		{
			DirectX::SimpleMath::Matrix wrist, ankle;
			const LimbIK* arm = LimbIK::Find(*warden, LimbRole::LeftArm);
			Require(arm && arm->TryGetEffectorWorldMatrix(wrist)
				&& TryGetBoneWorld(woman->GetComponent<Animator>(), HumanBone::RightFoot, ankle), "Drag pose");
			const float distance = (wrist.Translation() - ankle.Translation()).Length();
			maxDistance = (std::max)(maxDistance, distance);
		}
	}
	std::cout << "Maximum wrist to ankle distance " << maxDistance << std::endl;
	// 手首と手のひらの距離を含めても、手の長さを超えて離れないことを確認する。
	Require(maxDistance < 3.5f, "Ankle grip");
	Require(mover->IsEnabled() && look->IsEnabled() && enemy->IsActive(), "Resume play");
	Require(!warden->IsActive() && !woman->IsActive(), "Hide actors");
	Require(body->IsActive() && body->GetTransform()->GetParent() == sink->GetTransform(), "Body on kitchen sink");
	body->StartRuntime();
	body->UpdateRuntime();
	body->LateUpdateRuntime();
	Animator* rest = body->GetComponent<Animator>();
	DirectX::SimpleMath::Matrix pelvis;
	Require(TryGetBoneWorld(rest, HumanBone::Head, head) && TryGetBoneWorld(rest, HumanBone::Hips, pelvis), "Sink pose");
	// シンクのローカル座標に戻し、腰が天板のすぐ上にあり、頭が横方向に離れていることを調べる。
	const DirectX::SimpleMath::Matrix inverse = sink->GetTransform()->GetWorldMatrix().Invert();
	const DirectX::SimpleMath::Vector3 hip = (pelvis * inverse).Translation();
	const DirectX::SimpleMath::Vector3 skull = (head * inverse).Translation();
	Require(hip.y > 2.68f && hip.y < 3.4f && std::abs(hip.x) < 1.0f && std::abs(hip.z) < 1.0f
		&& skull.x > 1.5f && skull.y < 4.0f, "Horizontal pose on countertop");
	Require(door->GetTransform()->GetLocalPosition().Length() < 0.001f, "Close door");
	Require(player->GetTransform()->GetForward().z > 0.99f, "Keep player facing the hallway");
	player->GetTransform()->SetWorldPosition({162, 1.9f, 0});
	event->UpdateRuntime();
	player->GetTransform()->SetWorldPosition({162, 1.9f, 22});
	event->UpdateRuntime();
	Require(!warden->IsActive() && mover->IsEnabled(), "Single playback");
	Require(body->IsActive() && !sound.IsSEPlaying(SELabel::WomanShut, trigger), "Body stays and scream does not repeat");
}

/**
 * @brief 非表示のゲーム画面で演出とシーンの終了処理を検証する
 * @return 成功なら0、失敗なら1
 * @details
 * - 描画デバイスを初期化してAlphaSceneをPlayに切り替える
 * - 演出の検証後にシーンと描画リソースを解放する
 */
int main()
{
	try
	{
		_CrtSetReportMode(_CRT_ASSERT, _CRTDBG_MODE_FILE);
		_CrtSetReportFile(_CRT_ASSERT, _CRTDBG_FILE_STDERR);
		Require(SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)), "COM initialization");
		Require(SUCCEEDED(Renderer::InitDevice()), "D3D initialization");
		WindowManager gameView;
		WindowManager sceneView;
		Require(gameView.MakeWindow({800, 600, "Editor game view", false, false}), "GameView");
		Require(sceneView.MakeWindow({800, 600, "Editor scene view", false, false, true}), "SceneView");
		Debugger& debugger = Debugger::GetInstance();
		debugger.Init(gameView.GetWindowHandle(), Renderer::GetDevice(), Renderer::GetDeviceContext());
		// テスト中にユーザーのウィンドウ配置を読み書きしたり、独立したウィンドウを開いたりしない。
		ImGui::GetIO().IniFilename = nullptr;
		ImGui::GetIO().ConfigFlags &= ~ImGuiConfigFlags_ViewportsEnable;
		SceneManager& scenes = SceneManager::GetInstance();
		{
			Game game({&gameView, &sceneView});
			Require(_CrtCheckMemory() != 0, "Heap corruption after loading the initial scene");
			scenes.RequestChangeScene(SceneName::AlphaScene);
			game.EndFrame();
			scenes.RequestEnterPlayMode();
			game.EndFrame();
			CheckDrag(*scenes.GetCurrentScene());
		}
		scenes.Uninit();
		debugger.Uninit();
		ResourceManager::Clear();
		sceneView.UninitWindow();
		gameView.UninitWindow();
		Renderer::UninitDevice();
		Require(_CrtCheckMemory() != 0, "Heap corruption during shutdown");
		CoUninitialize();
		std::cout << "PASS: ContainmentDragEvent" << std::endl;
		std::_Exit(0);
	}
	catch (const std::exception& error)
	{
		std::cerr << "FAIL: " << error.what() << std::endl;
		std::_Exit(1);
	}
}
