#include "Asset/AssetRegistry.h"
#include "Component/Enemy/EnemyAIController.h"
#include "Component/Enemy/EnemyAreaAwareness.h"
#include "Component/Environment/RoofVisibilityController.h"
#include "Component/GameFlow/WakeUpCutscene.h"
#include "ComponentFactory.h"
#include "GameObject.h"
#include "InputAction.h"
#include "NavigationSystem.h"
#include "PlayerMover.h"
#include "Renderer.h"
#include "SceneManager.h"
#include "SoundDataBase.h"
#include "EngineTestSupport.h"
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include "RuntimeTestSupport.h"

namespace
{
	// AlphaSceneから外した、建物の屋根とその子、起き上がり演出とその演出だけが使うUI。
	constexpr const char* RemovedObjectNames[] =
	{
		"HouseRoof",
		"ContainmentCeiling",
		"ContainmentDuctCanopy",
		"ContainmentServiceRoof",
		"WakeUpCutscene",
		"WakeUpBlackout",
		"WakeUpMessage",
		"WakeUpMessageBand"
	};

	/**
	 * @brief 屋根・起き上がり演出・画面のUIが無く、敵の挙動を確かめるのに必要なプレイヤー・敵・ステージが残っていることを確かめる
	 * @param scene 確かめるNPCTestScene
	 */
	void CheckScene(Scene* scene)
	{
		for (const char* name : RemovedObjectNames)
		{
			Require(scene->FindGameObject(name) == nullptr, std::string(name) + " must be removed from NPCTestScene");
		}

		GameObject* enemy = nullptr;
		for (GameObject* object : scene->GetRawCurrentSceneGameObjects())
		{
			Require(!object->GetComponent<WakeUpCutscene>(), "NPCTestScene must not play the wake-up cutscene");
			// 画面に重なるUI（HUD・チュートリアル・ゲームオーバー・ゲームクリア）は外し、ワールド空間のオブジェクトだけを残す。
			Require(object->GetSpace() == GameObjectSpace::World, "NPCTestScene must not contain screen UI: " + object->GetName());
			if (object->GetComponent<EnemyAIController>())
			{
				enemy = object;
			}
		}
		Require(enemy && enemy->GetComponent<EnemyAreaAwareness>(), "The enemy with area awareness must remain");

		GameObject* player = scene->FindGameObject("Player");
		Require(player && player->GetTag() == Tag::Player && player->GetComponent<PlayerMover>(), "The playable player must remain");

		// 家の壁や床は残し、Play開始時に屋根を表示する処理だけを外す。
		GameObject* houseRoot = scene->FindGameObject("HouseRoot");
		Require(houseRoot && !houseRoot->GetComponent<RoofVisibilityController>(), "The house must remain without the roof controller");
	}
}

/** @brief NPCTestSceneの読込、AlphaSceneと同じNavMeshの読込、Play開始とStopでの復元を確かめる @return 成功なら0、失敗なら1 */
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

		Require(std::string(EnumUtility::GetName(SceneName::NPCTestScene)) == "NPCTestScene", "Scene list label");
		manager.RequestChangeScene(SceneName::NPCTestScene);
		manager.ApplyPendingChanges();
		Scene* scene = manager.GetCurrentScene();
		Require(scene && scene->GetSceneJsonPath() == "Json/NPCTestScene.json", "NPCTestScene must load its own scene JSON");
		scene->StartEditor();
		scene->UpdateEditor(0.0f);
		CheckScene(scene);
		Require(NavigationSystem::GetInstance().IsReady(), "NPCTestScene must load the same NavMesh as AlphaScene");
		const nlohmann::json snapshot = scene->SerializeScene();

		manager.RequestEnterPlayMode();
		manager.ApplyPendingChanges();
		Require(manager.IsSimulationRunning() && InputAction::GetCurrentActionMap() == ActionMap::Player, "NPCTestScene must start gameplay");
		StepRuntime(scene, 1.0f / 60.0f);
		// AlphaSceneではPlay開始時に屋根を表示するため、Play中も屋根が現れないことを確かめる。
		CheckScene(scene);

		manager.RequestStopPlayMode();
		manager.ApplyPendingChanges();
		Require(manager.IsEditMode() && manager.GetCurrentSceneName() == SceneName::NPCTestScene, "Stop must return to NPCTestScene");
		scene = manager.GetCurrentScene();
		scene->StartEditor();
		Require(scene->SerializeScene() == snapshot, "Stop must restore the NPCTestScene snapshot");

		manager.Uninit();
		std::cout << "PASS: NPCTestScene loads without the roof, wake-up cutscene and screen UI, keeps the player, enemy and NavMesh, and restores after Play/Stop\n";
		std::cout.flush();
		// シーンを残したまま静的オブジェクトの破棄へ進むとプロセスが終了しない場合があるため、ここで終える。
		std::_Exit(0);
	}
	catch (const std::exception& error)
	{
		std::filesystem::current_path(projectDir);
		std::cerr << "FAIL: " << error.what() << '\n';
		std::cerr.flush();
		std::_Exit(1);
	}
}
