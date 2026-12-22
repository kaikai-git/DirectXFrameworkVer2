#include "ComponentFactory.h"
#include "SceneManager.h"
#include "GameObject.h"
#include "Transform.h"
#include "Asset/AssetRegistry.h"
#include "BoxCollider.h"
#include "CapsuleCollider.h"
#include "MeshRenderer.h"
#include "LightComponent.h"
#include "CameraComponent.h"
#include "FirstPersonCamera.h"
#include "PlayerMover.h"
#include "Player/PlayerCapture.h"
#include "Enemy/WeaponHitbox.h"
#include "Camera/CameraAnimation.h"
#include "Player/PlayerColliderMarker.h"
#include "Player/PlayerLightExposure.h"
#include "Enemy/EnemyAIController.h"
#include "Enemy/EnemyVision.h"
#include "Enemy/EnemyAnimator.h"
#include "NavMesh/NavMeshAgent.h"
#include "NavMesh/NavMeshSurface.h"
#include "NavigationSystem.h"
#include "MeshCollider.h"
#include "SkeletalMeshRenderer.h"
#include "InputAction.h"
#include "TestSupport.h"
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include "RuntimeTestSupport.h"

namespace
{
	bool Near(float a, float b) { return std::fabs(a - b) < 0.001f; }

	/**
	 * @brief 敵・プレイヤー・マップの実データと、視認・経路探索に必要な参照を確認する
	 * @param scene 確認するDebugScene
	 * @details
	 * - プレイヤーの掴み状態、カメラと敵の鉈の設定を調べる
	 * - マップとの接地、視認用マーカー、経路探索とライトの設定を検証する
	 */
	void CheckScene(Scene* scene)
	{
		Require(scene && scene->GetRawCurrentSceneGameObjects().size() == 9, "鉈の判定用オブジェクトを含めて9個のオブジェクトを読み込む");
		GameObject* player = scene->FindGameObject("Player");
		GameObject* stage = scene->FindGameObject("StageMap");
		GameObject* enemy = scene->FindGameObject("Enemy");
		GameObject* markers = scene->FindGameObject("PlayerMarkerCollider");
		GameObject* head = scene->FindGameObject("HeadMarker");
		GameObject* camera = scene->FindGameObject("Camera0");
		GameObject* editorCamera = scene->FindGameObject("Camera1");
		GameObject* lightObject = scene->FindGameObject("Light");
		Require(player && stage && enemy && markers && head && camera && editorCamera && lightObject, "Essential objects missing");
		Require(player->GetTag() == Tag::Player && player->GetComponent<PlayerMover>(), "Playable player missing");
		PlayerCapture* capture = player->GetComponent<PlayerCapture>();
		Require(capture && !capture->IsCaptured(), "開始時のプレイヤーは掴まれていない");
		Require(camera->GetComponent<CameraAnimation>(), "カメラにジャンプスケアが設定されている");
		GameObject* hitbox = scene->FindGameObject("CleaverHitbox");
		Require(hitbox && hitbox->GetParent() == enemy && hitbox->GetComponent<WeaponHitbox>(),
			"敵の子に家具攻撃用の鉈の判定がある");
		Require(camera->GetComponent<CameraComponent>() && camera->GetComponent<FirstPersonCamera>()
			&& editorCamera->GetComponent<CameraComponent>(), "Game and editor cameras missing");
		Require(camera->GetParent() == player, "Game camera must stay under player");
		Require(player->GetComponent<PlayerMover>()->SaveComponent()["PlayerCamera"] == camera->GetUUID(), "Player camera UUID reference");
		Require(Near(camera->GetTransform()->GetLocalPosition().y, 16.0f), "Camera eye height");
		CapsuleCollider* capsule = player->GetComponent<CapsuleCollider>();
		MeshCollider* meshCollider = stage->GetComponent<MeshCollider>();
		Require(capsule && meshCollider && capsule->IsEnabled() && meshCollider->IsEnabled(), "Collision components missing");
		Require(stage->GetComponent<MeshRenderer>() && stage->GetComponent<MeshRenderer>()->GetStaticMesh(), "Stage model must load");
		Require(stage->GetParent() == nullptr && Near(stage->GetTransform()->GetLocalScale().x, 5.0f), "Stage must preserve its original world scale without helper roots");
		const Physics::Capsule worldCapsule = capsule->GetWorldCapsule();
		// カプセルのbottomは半球中心なので、半径を引いて実際の足元を求める。
		const float footHeight = worldCapsule.bottom.y - worldCapsule.radius;
		const DirectX::SimpleMath::Vector3 position = player->GetTransform()->GetWorldPosition();
		float groundDistance = 0.0f;
		// プレイヤー自身や視認マーカーを拾わず、マップの床に足元が接していることを確認する。
		Require(meshCollider->Raycast({ { position.x, footHeight + 1.0f, position.z }, { 0, -1, 0 }, 4.0f }, groundDistance)
			&& Near(groundDistance, 1.0f), "Player feet must align with the stage floor");
		Require(markers->GetParent() == player && markers->GetComponent<PlayerColliderMarker>()
			&& markers->GetComponent<PlayerLightExposure>() && head->GetParent() == markers
			&& head->GetComponent<BoxCollider>(), "Enemy vision marker hierarchy missing");
		Require(enemy->GetComponent<SkeletalMeshRenderer>() && enemy->GetComponent<CapsuleCollider>()
			&& enemy->GetComponent<NavMeshAgent>() && enemy->GetComponent<EnemyAIController>()
			&& enemy->GetComponent<EnemyVision>() && enemy->GetComponent<EnemyAnimator>(), "Functional enemy missing");
		Require(stage->GetComponent<NavMeshSurface>() && NavigationSystem::GetInstance().IsReady(), "Stage navigation must load");
		std::vector<DirectX::SimpleMath::Vector3> path;
		Require(NavigationSystem::GetInstance().FindPath(enemy->GetTransform()->GetWorldPosition(), position, path)
			&& !path.empty(), "Enemy must be able to reach the player spawn");
		const LightComponent* light = lightObject->GetComponent<LightComponent>();
		Require(light && light->IsEnabled() && light->GetIntensity() > 0 && light->GetLightData().range > 0, "Scene lighting missing");
	}
}

/** @brief DebugSceneの読込、操作開始、Pause、Stop復元と削除済みシーンの参照整理を検証する @return 成功なら0、失敗なら1 */
int main()
{
	SceneManager& manager = SceneManager::GetInstance();
	try
	{
		Require(SUCCEEDED(Renderer::InitDevice()), "D3D initialization failed");
		ComponentFactory::RegisterComponents();
		AssetRegistry::GetInstance().Init(std::filesystem::current_path() / "assets");
		Require(std::string(EnumUtility::GetName(SceneName::DebugScene)) == "DebugScene", "Scene list label");
		Require(!std::filesystem::exists("Json/TestScene.json") && !std::filesystem::exists("Json/TestScene2.json"), "Old scene JSON must be removed");
		manager.RequestChangeScene(SceneName::DebugScene);
		manager.ApplyPendingChanges();
		Scene* scene = manager.GetCurrentScene();
		scene->StartEditor();
		CheckScene(scene);
		const nlohmann::json snapshot = scene->SerializeScene();
		manager.RequestEnterPlayMode(); manager.ApplyPendingChanges();
		Require(manager.IsSimulationRunning() && InputAction::GetCurrentActionMap() == ActionMap::Player, "DebugScene starts gameplay");
		CheckScene(scene);
		// ランダムな巡回先へ向きを変える前に、保存された初期配置での視認を確認する。
		EnemyVision* vision = scene->FindGameObject("Enemy")->GetComponent<EnemyVision>();
		StepRuntime(vision, 0.0f);
		Require(vision->GetTarget() == scene->FindGameObject("Player") && vision->CanSeeTarget(), "Enemy must detect the player through the minimal marker setup");
		StepRuntime(scene, 0.0f);
		CheckScene(scene);
		manager.RequestPausePlayMode(); manager.ApplyPendingChanges();
		Require(manager.IsPaused(), "Pause transition");
		scene->FindGameObject("Player")->GetTransform()->SetLocalPosition(10, 0, 0);
		manager.RequestStopPlayMode(); manager.ApplyPendingChanges();
		Require(manager.IsEditMode() && manager.GetCurrentSceneName() == SceneName::DebugScene, "Stop returns to DebugScene");
		scene = manager.GetCurrentScene(); scene->StartEditor();
		Require(scene->SerializeScene() == snapshot, "Stop restores the complete scene snapshot");
		CheckScene(scene);
		manager.Uninit();
		std::cout << "PASS: DebugScene minimal enemy/player/map, vision markers, navigation, ground alignment, cameras, light, Play/Pause/Stop restoration\n";
		return 0;
	}
	catch (const std::exception& error)
	{
		manager.Uninit();
		std::cerr << "FAIL: " << error.what() << '\n';
		return 1;
	}
}
