#include "AI/AreaAwarenessMap.h"
#include "AI/EnemyAIBlackBoard.h"
#include "AI/EnemyAIContext.h"
#include "AI/EnemyStateMachine.h"
#include "AI/StateSearch.h"
#include "Asset/AssetRegistry.h"
#include "Component/Enemy/EnemyAIController.h"
#include "Component/Enemy/EnemyAreaAwareness.h"
#include "Component/Enemy/PatrolRouteComponent.h"
#include "ComponentFactory.h"
#include "Enemy/EnemyMover.h"
#include "GameObject.h"
#include "Renderer.h"
#include "SceneManager.h"
#include "SoundDataBase.h"
#include "System/Debug/EnemyPerceptionDebugSettings.h"
#include "Transform.h"
#include "EngineTestSupport.h"
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>
#include "RuntimeTestSupport.h"

using namespace DirectX::SimpleMath;

namespace
{
	constexpr float FrameTime = 1.0f / 60.0f;

	// プレイヤーを見失った地点として選ぶ、敵からの水平距離の範囲。
	// 近すぎると振り向くだけで見えてしまい、遠すぎると捜索の時間内に近づけないため、歩いて数秒の距離にする。
	constexpr float MinLostDistance = 40.0f;
	constexpr float MaxLostDistance = 90.0f;

	// 捜索を進める時間の上限。StateSearchが諦めるまでの時間（30秒）に余裕を足す。
	constexpr float MaxSimulatedTime = 35.0f;

	/** @brief Play中のNPCTestSceneで、捜索を確かめる敵とそのComponent */
	struct SearchScene
	{
		Scene* scene = nullptr;
		GameObject* enemy = nullptr;
		Transform* transform = nullptr;
		EnemyMover* mover = nullptr;
		EnemyAreaAwareness* awareness = nullptr;
		PatrolRouteComponent* patrolRoute = nullptr;	//巡回ステートは巡回地点が無いとすぐ待機へ移るため、捜索を諦めて巡回へ戻ったことを確かめるのに使う
	};

	/**
	 * @brief NPCTestSceneをPlayし、敵自身のAIを止めて、テストで作ったステートだけで敵を動かせるようにする
	 * @return Play中のシーンと敵のComponent
	 */
	SearchScene StartScene()
	{
		SceneManager& manager = SceneManager::GetInstance();
		manager.RequestChangeScene(SceneName::NPCTestScene);
		manager.ApplyPendingChanges();

		SearchScene result;
		result.scene = manager.GetCurrentScene();
		Require(result.scene, "NPCTestScene must load");
		result.scene->StartEditor();
		result.scene->UpdateEditor(0.0f);

		for (GameObject* object : result.scene->GetRawCurrentSceneGameObjects())
		{
			if (object->GetComponent<EnemyAIController>())
			{
				result.enemy = object;
				break;
			}
		}
		Require(result.enemy, "NPCTestScene must have an enemy");

		// 敵自身のAIが同じEnemyMoverへ別の行き先を指示しないよう止め、テストで作ったステートだけで動かす。
		result.enemy->GetComponent<EnemyAIController>()->SetEnabled(false);

		manager.RequestEnterPlayMode();
		manager.ApplyPendingChanges();
		Require(manager.IsSimulationRunning(), "Play must start");

		result.transform = result.enemy->GetComponent<Transform>();
		result.mover = result.enemy->GetComponent<EnemyMover>();
		result.awareness = result.enemy->GetComponent<EnemyAreaAwareness>();
		result.patrolRoute = result.enemy->GetComponent<PatrolRouteComponent>();
		Require(result.transform && result.mover && result.awareness && result.patrolRoute, "The enemy must have a transform, a mover, area awareness and a patrol route");

		// NavMeshの読み込みと、それを待って行うグリッドの構築を済ませる。
		for (int frame = 0; frame < 10; ++frame)
		{
			StepRuntime(result.scene, FrameTime);
		}
		Require(result.awareness->GetMap().GetNodeCount() > 0, "The area grid must be built");
		return result;
	}

	/**
	 * @brief 敵の視界に入らない背後で、歩いて数秒の距離にあるノードを、プレイヤーを見失った地点として選ぶ
	 * @param searchScene 捜索を確かめる敵
	 * @return 選んだノードの番号。条件に合うノードが無い場合は-1
	 */
	int FindNodeBehindEnemy(const SearchScene& searchScene)
	{
		const Vector3 enemyPosition = searchScene.transform->GetWorldPosition();
		Vector3 forward = searchScene.transform->GetForward();
		forward.y = 0.0f;
		// 背後かどうかを、ノードへの向きとの内積をノードまでの距離と比べて判断するため、正面を単位ベクトルにそろえる。
		forward.Normalize();

		const std::vector<AreaAwarenessMap::Node>& nodes = searchScene.awareness->GetMap().GetNodes();
		int bestNode = -1;
		float bestDistance = 0.0f;
		for (int index = 0; index < static_cast<int>(nodes.size()); ++index)
		{
			Vector3 toNode = nodes[index].position - enemyPosition;
			toNode.y = 0.0f;
			const float distance = toNode.Length();
			if (distance < MinLostDistance || distance > MaxLostDistance)
			{
				continue;
			}

			// 正面から120°以上離れた背後のノードだけを選ぶ。内積が「距離 × cos120°」より大きければ、視界の側にある。
			if (toNode.Dot(forward) > -0.5f * distance)
			{
				continue;
			}

			// 範囲内では遠い方を選び、振り向くだけで終わらず歩いて探しに行く状況にする。
			if (distance > bestDistance)
			{
				bestNode = index;
				bestDistance = distance;
			}
		}
		return bestNode;
	}

	/** @brief 居場所の推測を持たない敵は、従来どおり最後に見た位置へ向かうことを確かめる */
	void TestLastKnownSearch(const SearchScene& searchScene)
	{
		EnemyAIBlackBoard blackboard;
		EnemyStateMachine stateMachine;
		EnemyAIContext context;
		context.stateMachine = &stateMachine;
		context.enemyAIBlackBoard = &blackboard;
		context.enemyMover = searchScene.mover;
		stateMachine.Init(&context, EnemyStateType::Idle);

		const int lostNode = FindNodeBehindEnemy(searchScene);
		Require(lostNode >= 0, "A walkable node behind the enemy must exist");
		blackboard.mLastKnownPlayerPosition = searchScene.awareness->GetMap().GetNodes()[lostNode].position;

		StateSearch search(&context);
		search.EnterState();
		Require(!search.IsTrackingPresence() && search.GetTargetNode() == -1, "Without area awareness the search must not follow presence");
		Require(searchScene.mover->HasPath(), "Without area awareness the search must head for the last known position");
		search.ExitState();
	}

	/**
	 * @brief 存在確率をたどる捜索で、確率のある場所へ向かい、確かめながら行き先を移し、最後は諦めて巡回へ戻ることを確かめる
	 */
	void TestPresenceSearch(const SearchScene& searchScene)
	{
		EnemyAIBlackBoard blackboard;
		EnemyStateMachine stateMachine;
		EnemyAIContext context;
		context.stateMachine = &stateMachine;
		context.enemyAIBlackBoard = &blackboard;
		context.enemyMover = searchScene.mover;
		context.areaAwareness = searchScene.awareness;
		context.patrolRoute = searchScene.patrolRoute;
		stateMachine.Init(&context, EnemyStateType::Idle);

		// 敵の背後でプレイヤーを見失った状況を作る。
		const int lostNode = FindNodeBehindEnemy(searchScene);
		Require(lostNode >= 0, "A walkable node behind the enemy must exist");
		const AreaAwarenessMap& map = searchScene.awareness->GetMap();
		const Vector3 lostPosition = map.GetNodes()[lostNode].position;
		searchScene.awareness->NotifyPlayerPosition(lostPosition);
		blackboard.mLastKnownPlayerPosition = lostPosition;
		Require(map.HasPresence(), "Notifying the player's position must start the presence estimate");

		// 行き先を選ぶ処理の重さを、AlphaSceneと同じステージの規模で記録しておく。
		const std::chrono::steady_clock::time_point selectionStart = std::chrono::steady_clock::now();
		constexpr int SelectionRepeats = 20;
		for (int repeat = 0; repeat < SelectionRepeats; ++repeat)
		{
			searchScene.awareness->FindSearchTarget(100.0f, {});
		}
		const double selectionMilliseconds =
			std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - selectionStart).count() / SelectionRepeats;

		StateSearch search(&context);
		search.EnterState();
		Require(search.IsTrackingPresence(), "With a presence estimate the search must follow it");
		const int firstTarget = search.GetTargetNode();
		Require(firstTarget >= 0 && map.GetNodes()[firstTarget].presence > 0.0f, "The first target must be a place with presence");
		Require(searchScene.mover->HasPath(), "The search must start walking to the target");

		const Vector3 startPosition = searchScene.transform->GetWorldPosition();
		float elapsed = 0.0f;
		float maxTravel = 0.0f;
		int targetChanges = 0;
		int lastTarget = firstTarget;
		bool hadPresenceAtEnd = true;

		// 捜索が諦めて巡回へ移るまで、シーン（移動・視界・存在確率の更新）と捜索を1フレームずつ進める。
		while (elapsed < MaxSimulatedTime && stateMachine.GetCurrentState() != EnemyStateType::Patrol)
		{
			StepRuntime(searchScene.scene, FrameTime);
			hadPresenceAtEnd = map.HasPresence();
			search.UpdateState(FrameTime);
			elapsed += FrameTime;

			maxTravel = (std::max)(maxTravel, Vector3::Distance(startPosition, searchScene.transform->GetWorldPosition()));
			const int target = search.GetTargetNode();
			if (target >= 0 && target != lastTarget)
			{
				++targetChanges;
				lastTarget = target;
			}
		}

		Require(stateMachine.GetCurrentState() == EnemyStateType::Patrol, "The search must give up and return to patrol");
		Require(elapsed > 1.0f, "The search must not give up right after it starts");
		Require(maxTravel > 20.0f, "The enemy must walk toward the places with presence");
		Require(targetChanges >= 1, "The search must move on to other places as places are checked");

		std::cout << "Presence search: " << elapsed << " s until giving up ("
			<< (hadPresenceAtEnd ? "time limit" : "every place with presence checked") << "), "
			<< targetChanges << " target changes, walked up to " << maxTravel << " units, "
			<< selectionMilliseconds << " ms per target selection\n";
	}
}

/** @brief 見失ったプレイヤーを、存在確率の高い場所を順に確かめて探すことを、NPCTestSceneの敵で検証する */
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

		// シーンの本物のプレイヤーを見つけて推測が上書きされないよう、視界による発見だけを止める。場所の確認は続ける。
		EnemyPerceptionDebugSettings::SetPlayerVisionBlocked(true);

		const SearchScene searchScene = StartScene();
		TestLastKnownSearch(searchScene);
		TestPresenceSearch(searchScene);

		manager.Uninit();
		std::cout << "PASS: search heads for the last known position without area awareness, follows presence to reachable places, "
			"moves on as places are checked, and gives up to patrol\n";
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
