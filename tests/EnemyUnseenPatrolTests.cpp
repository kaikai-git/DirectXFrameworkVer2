#include "AI/AreaAwarenessMap.h"
#include "AI/EnemyAIBlackBoard.h"
#include "AI/EnemyAIContext.h"
#include "AI/EnemyStateMachine.h"
#include "AI/StatePatrol.h"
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
#include "Transform.h"
#include "EngineTestSupport.h"
#include <algorithm>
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

	// 巡回を進める時間。未確認度が0から1へ戻るまでの60秒より短くし、
	// 一度見た場所が未確認へ戻りきって、どこを見たかを数えられなくなるのを防ぐ。
	constexpr float PatrolSimulatedTime = 40.0f;

	/** @brief Play中のNPCTestSceneで、巡回を確かめる敵とそのComponent */
	struct PatrolScene
	{
		Scene* scene = nullptr;
		GameObject* enemy = nullptr;
		Transform* transform = nullptr;
		EnemyMover* mover = nullptr;
		EnemyAreaAwareness* awareness = nullptr;
		PatrolRouteComponent* patrolRoute = nullptr;	//Patrol By Unseenを切ったときに、巡回地点を回ることを確かめるのに使う
	};

	/**
	 * @brief NPCTestSceneをPlayし、敵自身のAIを止めて、テストで作ったステートだけで敵を動かせるようにする
	 * @return Play中のシーンと敵のComponent
	 */
	PatrolScene StartScene()
	{
		SceneManager& manager = SceneManager::GetInstance();
		manager.RequestChangeScene(SceneName::NPCTestScene);
		manager.ApplyPendingChanges();

		PatrolScene result;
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
		Require(result.awareness->IsUnseenPatrolEnabled(), "Patrol By Unseen must be on by default");

		// NavMeshの読み込みと、それを待って行うグリッドの構築を済ませる。
		for (int frame = 0; frame < 10; ++frame)
		{
			StepRuntime(result.scene, FrameTime);
		}
		Require(result.awareness->GetMap().GetNodeCount() > 0, "The area grid must be built");
		return result;
	}

	/**
	 * @brief グリッドを作ってから一度でも見たノードの数を数える
	 * @param map 数えるグリッド
	 * @return 未確認度が1未満のノードの数。未確認度は見ると0になり、60秒かけて1へ戻るため、それより短い時間なら見たノードを数えられる
	 */
	int CountSeenNodes(const AreaAwarenessMap& map)
	{
		int count = 0;
		for (const AreaAwarenessMap::Node& node : map.GetNodes())
		{
			if (node.unseen < 1.0f)
			{
				++count;
			}
		}
		return count;
	}

	/**
	 * @brief テストで作ったステートを動かすための参照を、敵のComponentからまとめる
	 * @param patrolScene 巡回を確かめる敵
	 * @param stateMachine 巡回ステートが遷移を頼む状態機械
	 * @param blackboard 巡回ステートが知覚の結果を読むブラックボード
	 * @return 巡回ステートに渡すContext
	 */
	EnemyAIContext MakeContext(const PatrolScene& patrolScene, EnemyStateMachine& stateMachine, EnemyAIBlackBoard& blackboard)
	{
		EnemyAIContext context;
		context.stateMachine = &stateMachine;
		context.enemyAIBlackBoard = &blackboard;
		context.enemyMover = patrolScene.mover;
		context.areaAwareness = patrolScene.awareness;
		context.patrolRoute = patrolScene.patrolRoute;
		return context;
	}

	/** @brief Patrol By Unseenを切った敵は、未確認度を使わず、従来どおり巡回地点へ向かうことを確かめる */
	void TestRoutePatrolWhenDisabled(const PatrolScene& patrolScene)
	{
		EnemyAIBlackBoard blackboard;
		EnemyStateMachine stateMachine;
		EnemyAIContext context = MakeContext(patrolScene, stateMachine, blackboard);
		stateMachine.Init(&context, EnemyStateType::Idle);

		patrolScene.awareness->SetUnseenPatrolEnabled(false);
		StatePatrol patrol(&context);
		patrol.EnterState();
		Require(!patrol.IsUnseenPatrol() && patrol.GetTargetNode() == -1, "With Patrol By Unseen off, the patrol must not choose places by unseen");
		Require(patrolScene.mover->HasPath(), "With Patrol By Unseen off, the patrol must head for a patrol point");
		patrol.ExitState();
		patrolScene.awareness->SetUnseenPatrolEnabled(true);
	}

	/**
	 * @brief 未確認度で巡回する敵が、まだ見ていない場所へ歩いて行き、見えた場所から次の場所へ移り、立ち止まったままより広く見て回ることを確かめる
	 */
	void TestUnseenPatrol(const PatrolScene& patrolScene)
	{
		EnemyAIBlackBoard blackboard;
		EnemyStateMachine stateMachine;
		EnemyAIContext context = MakeContext(patrolScene, stateMachine, blackboard);
		stateMachine.Init(&context, EnemyStateType::Idle);

		const AreaAwarenessMap& map = patrolScene.awareness->GetMap();
		// 立ち止まったまま見回せた範囲。巡回でこれよりどれだけ広く見られたかを比べる。
		const int seenAtStart = CountSeenNodes(map);

		StatePatrol patrol(&context);
		patrol.EnterState();
		Require(patrol.IsUnseenPatrol(), "With Patrol By Unseen on, the patrol must choose places by unseen");
		const int firstTarget = patrol.GetTargetNode();
		Require(firstTarget >= 0 && map.GetNodes()[firstTarget].unseen > 0.0f, "The first target must be a place not seen recently");
		Require(patrolScene.mover->HasPath(), "The patrol must start walking to the target");

		const Vector3 startPosition = patrolScene.transform->GetWorldPosition();
		float maxTravel = 0.0f;
		int targetChanges = 0;
		int changesBeforeSeen = 0;	//行き先を見ないまま次の場所へ移った回数。経路を失った場合だけ起こる
		int lastTarget = firstTarget;
		float lastTargetUnseen = map.GetNodes()[firstTarget].unseen;
		bool isLastTargetSeen = false;	//今の行き先を、選んでから一度でも見たか

		for (float elapsed = 0.0f; elapsed < PatrolSimulatedTime; elapsed += FrameTime)
		{
			StepRuntime(patrolScene.scene, FrameTime);
			patrol.UpdateState(FrameTime);

			maxTravel = (std::max)(maxTravel, Vector3::Distance(startPosition, patrolScene.transform->GetWorldPosition()));

			// 未確認度は見たときにしか下がらないため、選んだときより下がっていれば、その後に見えたか着いたと分かる。
			// 行き先が移った後では前の行き先の値が戻り始めているため、毎フレーム調べておく。
			if (lastTarget < map.GetNodeCount() && map.GetNodes()[lastTarget].unseen < lastTargetUnseen)
			{
				isLastTargetSeen = true;
			}

			const int target = patrol.GetTargetNode();
			if (target < 0 || target == lastTarget)
			{
				continue;
			}

			// 行き先は、見えたか着いた（着いた場所は見たことにする）ときに移る。見ないまま移るのは経路を失った場合だけ。
			if (!isLastTargetSeen)
			{
				++changesBeforeSeen;
			}
			++targetChanges;
			lastTarget = target;
			lastTargetUnseen = map.GetNodes()[target].unseen;
			isLastTargetSeen = false;
		}

		const int seenAtEnd = CountSeenNodes(map);
		std::cout << "Unseen patrol: " << targetChanges << " target changes (" << changesBeforeSeen << " before the target was seen), walked up to "
			<< maxTravel << " units, seen nodes " << seenAtStart << " -> " << seenAtEnd << " of " << map.GetNodeCount() << "\n";

		Require(targetChanges >= 3, "The patrol must move on to other places as places are seen");
		Require(changesBeforeSeen <= 1, "The patrol must move on only after the target has been seen or reached");
		Require(maxTravel > 40.0f, "The enemy must walk to the places not seen");
		Require(seenAtEnd >= seenAtStart * 2, "Patrolling must see far more of the stage than standing still");
		patrol.ExitState();
	}
}

/** @brief 未確認度を使った巡回で、長く見ていない場所を順に見て回ることを、NPCTestSceneの敵で検証する */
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

		const PatrolScene patrolScene = StartScene();
		TestRoutePatrolWhenDisabled(patrolScene);
		TestUnseenPatrol(patrolScene);

		manager.Uninit();
		std::cout << "PASS: patrol follows the route with Patrol By Unseen off, and with it on walks to places not seen, "
			"moves on as they are seen, and sees far more than standing still\n";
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
