#include "Component/Enemy/EnemyAIController.h"
#include "Component/Enemy/EnemyMover.h"
#include "Asset/AssetRegistry.h"
#include "ComponentFactory.h"
#include "GameObject.h"
#include "NavigationSystem.h"
#include "Renderer.h"
#include "SceneManager.h"
#include "SoundDataBase.h"
#include "Transform.h"
#include "System/Debug/EnemyBehaviorDebugSettings.h"
#include "TestSupport.h"
#include "PatrolTestSupport.h"
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <vector>
#include "RuntimeTestSupport.h"

using namespace DirectX::SimpleMath;

namespace
{
	constexpr float FrameTime = 1.0f / 60.0f;
	constexpr float Tolerance = 1.0e-6f;

	/** @brief 更新中にTimeから取得した経過時間を、呼ばれた回数が分かるよう1回ずつ記録する */
	class DeltaTimeProbe : public Component
	{
		DECLARE_COMPONENT(DeltaTimeProbe)
	public:
		explicit DeltaTimeProbe(GameObject* owner) : Component(owner) {}
		std::vector<float> mDeltaTimes;
		void UpdateRuntime() override { mDeltaTimes.push_back(Time::GetDeltaTime()); }
	};

	bool IsNear(float a, float b)
	{
		return std::fabs(a - b) <= Tolerance;
	}

	/**
	 * @brief AlphaSceneをPlay状態にし、全オブジェクトの開始処理を終えたキッチンの敵を返す
	 * @return キッチンの敵
	 */
	GameObject* EnterAlphaScenePlay()
	{
		auto& manager = SceneManager::GetInstance();
		Scene* scene = manager.GetCurrentScene();
		Require(scene != nullptr, "AlphaScene must load");
		scene->StartEditor();
		// AlphaSceneでは敵を巡回から始める設定にしているため、調理中の敵への操作を確かめるこのテストでは、
		// Play前に調理から始める設定へ切り替える。Skip Cookingがこの設定より優先されることも、この状態で確かめられる。
		GameObject* kitchenEnemy = scene->FindGameObject("Enemy");
		Require(kitchenEnemy != nullptr && kitchenEnemy->GetComponent<EnemyAIController>(), "AlphaScene must contain the enemy AI");
		kitchenEnemy->GetComponent<EnemyAIController>()->LoadComponent({ {"StartCooking", true} });
		// AlphaSceneの敵には巡回地点が配置されていない。巡回へ移った後の動きを確かめるため、検証用の経路を与える。
		// 経路のComponentはAIの開始時に取得されるので、Play前に追加しておく。
		if (!kitchenEnemy->GetComponent<PatrolRouteComponent>())
		{
			kitchenEnemy->AddComponent<PatrolRouteComponent>();
		}
		// 調理を飛ばす設定ではPlay開始と同時に巡回が始まるため、地点もPlay前に必要になる。
		// 地点はNavMeshの上から選ぶので、前回のPlayで読み込んだNavMeshが残っている場合だけPlay前に置ける。
		const bool canPlacePointsBeforePlay = NavigationSystem::GetInstance().IsReady();
		if (canPlacePointsBeforePlay)
		{
			AddPatrolPointsAroundEnemy(kitchenEnemy, 2);
		}
		manager.RequestEnterPlayMode();
		manager.ApplyPendingChanges();
		scene = manager.GetCurrentScene();
		StepRuntime(scene, 0.0f);
		StepRuntime(scene, 0.0f);
		Require(NavigationSystem::GetInstance().IsReady(), "AlphaScene navigation must load");

		GameObject* enemy = scene->FindGameObject("Enemy");
		Require(enemy != nullptr, "AlphaScene must contain the enemy");
		// 最初のPlayではNavMeshがここで初めて読み込まれる。敵は調理から始まるので、巡回へ移る前に地点を置けば間に合う。
		if (!canPlacePointsBeforePlay)
		{
			AddPatrolPointsAroundEnemy(enemy, 2);
		}
		Require(enemy->GetComponent<EnemyAIController>() && enemy->GetComponent<EnemyMover>(), "Enemy must have its AI and movement");

		// プレイヤーが視界に入って追跡や警戒へ移らないよう、検証中は家の外の遠くへ離しておく。
		GameObject* player = scene->FindGameObjectWithTag(Tag::Player);
		Require(player != nullptr, "AlphaScene must contain the player");
		player->GetTransform()->SetWorldPosition(Vector3(0.0f, -1000.0f, 0.0f));
		return enemy;
	}

	/**
	 * @brief 調理中の敵を、デバッグ操作ですぐに巡回させられることを確かめる
	 * @param enemy キッチンの敵
	 */
	void TestForcePatrol(GameObject* enemy)
	{
		auto* ai = enemy->GetComponent<EnemyAIController>();
		auto* mover = enemy->GetComponent<EnemyMover>();
		Require(ai->GetCurrentState() == EnemyStateType::Cook, "Kitchen enemy must start cooking");
		Require(!mover->HasPath(), "Cooking enemy must stay at its spot");

		ai->ForcePatrol();
		Require(ai->GetCurrentState() == EnemyStateType::Patrol, "Force Patrol must switch the cooking enemy to Patrol");
		Require(mover->HasPath(), "Patrolling enemy must head for a patrol point");
		Require(ai->GetBlackBoard().GetSuspicion() == 0.0f, "Force Patrol must clear suspicion");

		// 切り替えた後も、きっかけが無いまま調理へ戻らずに巡回の移動を続けることを確かめる。
		const Vector3 startPosition = enemy->GetTransform()->GetWorldPosition();
		for (int frame = 0; frame < 30; ++frame)
		{
			StepRuntime(enemy, FrameTime);
		}
		Require(ai->GetCurrentState() == EnemyStateType::Patrol, "Enemy must keep patrolling after Force Patrol");
		Require((enemy->GetTransform()->GetWorldPosition() - startPosition).Length() > 0.1f, "Patrolling enemy must walk");
	}

	/**
	 * @brief デバッグ設定の倍率を反映させてから、敵を1フレーム更新したときに記録された経過時間を返す
	 * @param enemy 更新する敵
	 * @param probe 敵に追加した記録用Component
	 * @param timeScale 設定する倍率
	 * @return 計測したフレームで記録用Componentが取得した経過時間の一覧
	 */
	std::vector<float> MeasureFrame(GameObject* enemy, DeltaTimeProbe* probe, float timeScale)
	{
		EnemyBehaviorDebugSettings::SetTimeScale(timeScale);
		// AIが倍率をGameObjectへ渡すのは更新中で、GameObjectは更新前に倍率を読むため、1フレーム進めてから計測する。
		StepRuntime(enemy, FrameTime);
		probe->mDeltaTimes.clear();
		StepRuntime(enemy, FrameTime);
		return probe->mDeltaTimes;
	}

	/**
	 * @brief 倍率を適用した1回の更新で敵を進め、同じフレームのほかのオブジェクトに影響しないことを確かめる
	 * @param enemy キッチンの敵
	 */
	void TestTimeScale(GameObject* enemy)
	{
		auto* probe = enemy->AddComponent<DeltaTimeProbe>();
		Require(probe != nullptr, "Probe must be added to the enemy");

		// 倍率を変えた直後のフレームは、まだ前の倍率で更新される。
		EnemyBehaviorDebugSettings::SetTimeScale(3.0f);
		probe->mDeltaTimes.clear();
		StepRuntime(enemy, FrameTime);
		Require(probe->mDeltaTimes.size() == 1 && IsNear(probe->mDeltaTimes[0], FrameTime), "New time scale must apply from the next frame");
		Require(IsNear(enemy->GetTimeScale(), 3.0f), "Enemy AI must pass the debug time scale to its GameObject");

		std::vector<float> deltaTimes = MeasureFrame(enemy, probe, 3.0f);
		Require(deltaTimes.size() == 1 && IsNear(deltaTimes[0], FrameTime * 3.0f), "x3 must update once with three frames of time");

		deltaTimes = MeasureFrame(enemy, probe, 2.5f);
		Require(deltaTimes.size() == 1 && IsNear(deltaTimes[0], FrameTime * 2.5f), "x2.5 must update once with scaled time");

		deltaTimes = MeasureFrame(enemy, probe, 0.5f);
		Require(deltaTimes.size() == 1 && IsNear(deltaTimes[0], FrameTime * 0.5f), "x0.5 must update once with half a frame");

		// 停止中も更新は呼ばれ続けるため、倍率を戻せば再び動き出す。
		deltaTimes = MeasureFrame(enemy, probe, 0.0f);
		Require(deltaTimes.size() == 1 && deltaTimes[0] == 0.0f, "x0 must freeze the enemy without skipping its update");
		deltaTimes = MeasureFrame(enemy, probe, 1.0f);
		Require(deltaTimes.size() == 1 && IsNear(deltaTimes[0], FrameTime), "Enemy must resume after leaving x0");

		deltaTimes = MeasureFrame(enemy, probe, 20.0f);
		Require(IsNear(EnemyBehaviorDebugSettings::GetTimeScale(), GameObject::MaxTimeScale), "Time scale must be clamped to the maximum");
		Require(deltaTimes.size() == 1 && IsNear(deltaTimes[0], FrameTime * GameObject::MaxTimeScale), "Clamped time scale must limit the scaled time");
		Require(IsNear(Time::GetDeltaTime(), FrameTime), "Time must return to the frame value after the enemy updates");

		// フレームを切り替えずに別のオブジェクトを更新し、直前の敵の倍率が残っていないことを確かめる。
		GameObject normalSpeedObject;
		auto* normalSpeedProbe = normalSpeedObject.AddComponent<DeltaTimeProbe>();
		normalSpeedObject.UpdateRuntime();
		Require(normalSpeedProbe->mDeltaTimes.size() == 1 && IsNear(normalSpeedProbe->mDeltaTimes[0], FrameTime),
			"A second object in the same frame must update once at its own speed");

		GameObject* player = SceneManager::GetInstance().GetCurrentScene()->FindGameObjectWithTag(Tag::Player);
		Require(IsNear(player->GetTimeScale(), 1.0f), "Enemy time scale must not affect the player");

		EnemyBehaviorDebugSettings::SetTimeScale(1.0f);
	}

	/**
	 * @brief 調理を飛ばす設定と行動速度が、Stopしてから次のPlayでも効くことを確かめる
	 */
	void TestSettingsSurvivePlayRestart()
	{
		auto& manager = SceneManager::GetInstance();
		manager.RequestStopPlayMode();
		manager.ApplyPendingChanges();
		Require(manager.IsEditMode(), "Stop must return to Edit");

		EnemyBehaviorDebugSettings::SetCookingSkipped(true);
		EnemyBehaviorDebugSettings::SetTimeScale(2.0f);
		GameObject* enemy = EnterAlphaScenePlay();
		auto* ai = enemy->GetComponent<EnemyAIController>();
		Require(ai->GetCurrentState() == EnemyStateType::Patrol, "Skip Cooking must start the kitchen enemy in Patrol");
		Require(IsNear(enemy->GetTimeScale(), 2.0f), "Time scale must apply from the start of Play");

		EnemyBehaviorDebugSettings::SetCookingSkipped(false);
		EnemyBehaviorDebugSettings::SetTimeScale(1.0f);
	}
}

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

		manager.RequestChangeScene(SceneName::AlphaScene);
		manager.ApplyPendingChanges();
		GameObject* enemy = EnterAlphaScenePlay();
		TestForcePatrol(enemy);
		TestTimeScale(enemy);
		TestSettingsSurvivePlayRestart();

		manager.Uninit();
		std::cout << "PASS: force patrol, skip cooking on Play, single scaled update, and frame time restoration\n";
		std::cout.flush();
		// シーンを破棄した後も静的オブジェクトの破棄でプロセスが終わらない場合があるため、ここで終える。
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
