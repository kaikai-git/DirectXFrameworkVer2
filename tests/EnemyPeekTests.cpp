#include "AI/AreaAwarenessMap.h"
#include "AI/EnemyAIBlackBoard.h"
#include "AI/EnemyAIContext.h"
#include "AI/EnemyStateMachine.h"
#include "AI/StatePatrol.h"
#include "AI/StateSearch.h"
#include "Asset/AssetRegistry.h"
#include "Component/Enemy/EnemyAIController.h"
#include "Component/Enemy/EnemyAnimator.h"
#include "Component/Enemy/EnemyAreaAwareness.h"
#include "Component/Enemy/EnemyPeekPlanner.h"
#include "ComponentFactory.h"
#include "Enemy/EnemyMover.h"
#include "Enemy/PeekPointComponent.h"
#include "GameObject.h"
#include "NavigationSystem.h"
#include "Renderer.h"
#include "SceneManager.h"
#include "Animation/Animator.h"
#include "SkeletalMeshRenderer.h"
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
	constexpr float FrameTime = 1.0f / 60.0f;
	// 立ち位置へ歩き、向きを合わせ、覗き込み終えるまでを待つ時間の上限。近くから歩かせるので、覗き込みの4.8秒に十分な余裕を足す。
	constexpr float MaxSimulatedTime = 30.0f;
	// 歩き始める位置を、立ち位置からこの距離だけ離す。遠いと歩く時間が延び、近すぎると歩かずに着いてしまう。
	constexpr float StartDistance = 12.0f;
	// 覗き込みを始めたときの、立ち位置からのずれと向きのずれの許容。NavMeshAgentは0.1以内で着いたとみなす。
	constexpr float StandTolerance = 0.3f;
	constexpr float FacingDotTolerance = 0.99f;
	// 手を家具に置いている時間の中ほど（v40は1.35～3.93秒）。この時刻の手首を確かめる。
	constexpr float ContactCheckTime = 2.5f;
	// 腕のIKで動かした手首が、計算どおりの量だけ動いたかの許容誤差（ゲーム内の単位）。腕を伸ばし切らない範囲のずらしなので、ほぼ一致する。
	constexpr float WristShiftTolerance = 0.05f;
	// 手首と掌の点の、水平なずれの許容（ゲーム内の単位、約6 cm）。
	// 接触オフセットはクリップを測った値で、実際の手首の位置との違いはこのテストで初めて分かるため、手が家具から外れて見えない大きさにする。
	constexpr float WristHorizontalTolerance = 1.0f;

	/** @brief Play中のAlphaSceneで、覗き込みを確かめるWardenとそのComponent */
	struct PeekScene
	{
		Scene* scene = nullptr;
		GameObject* enemy = nullptr;
		EnemyMover* mover = nullptr;
		EnemyPeekPlanner* planner = nullptr;
		EnemyAreaAwareness* awareness = nullptr;
		EnemyAnimator* animator = nullptr;
		SkeletalMeshRenderer* meshRenderer = nullptr;
		PeekPointComponent* bedPoint = nullptr;
	};

	/**
	 * @brief AlphaSceneをPlayし、Warden自身のAIを止めて、テストで作った捜索ステートだけで動かせるようにする
	 * @return Play中のシーンとWardenのComponent
	 */
	PeekScene StartScene()
	{
		SceneManager& manager = SceneManager::GetInstance();
		manager.RequestChangeScene(SceneName::AlphaScene);
		manager.ApplyPendingChanges();

		PeekScene result;
		result.scene = manager.GetCurrentScene();
		Require(result.scene, "AlphaScene must load");
		result.scene->StartEditor();
		result.scene->UpdateEditor(0.0f);

		result.enemy = result.scene->FindGameObject("Enemy");
		Require(result.enemy, "AlphaScene must contain the enemy");
		// Warden自身のAIが同じEnemyMoverへ別の行き先を指示しないよう止め、テストで作った捜索だけで動かす。
		result.enemy->GetComponent<EnemyAIController>()->SetEnabled(false);

		manager.RequestEnterPlayMode();
		manager.ApplyPendingChanges();
		Require(manager.IsSimulationRunning(), "Play must start");
		for (int frame = 0; frame < 10; ++frame)
		{
			StepRuntime(result.scene, FrameTime);
		}
		Require(NavigationSystem::GetInstance().IsReady(), "AlphaScene must have a NavMesh");

		result.mover = result.enemy->GetComponent<EnemyMover>();
		result.planner = result.enemy->GetComponent<EnemyPeekPlanner>();
		result.awareness = result.enemy->GetComponent<EnemyAreaAwareness>();
		result.animator = result.enemy->GetComponent<EnemyAnimator>();
		result.meshRenderer = result.enemy->GetComponent<SkeletalMeshRenderer>();
		Require(result.mover && result.planner && result.awareness && result.animator && result.meshRenderer,
			"The enemy must have a mover, a peek planner, area awareness, an animator and a skeletal mesh");
		Require(result.awareness->IsUnseenPatrolEnabled() && result.awareness->GetMap().GetNodeCount() > 0,
			"AlphaScene must patrol by unseen places and have the area grid built");

		for (PeekPointComponent* point : PeekPointComponent::GetInstances())
		{
			if (point->GetOwner()->GetName() == "PeekPoint_LongSide")
			{
				result.bedPoint = point;
			}
		}
		Require(result.bedPoint, "AlphaScene must have the bed peek point");
		return result;
	}

	/** @brief テストで作る捜索ステートと、その動作に要るAIのコンポーネント */
	struct SearchRig
	{
		EnemyAIBlackBoard blackboard;
		EnemyStateMachine stateMachine;
		EnemyAIContext context;
	};

	/**
	 * @brief 最後に見た位置を探す捜索（存在確率を使わない）を動かすためのコンポーネントを用意する
	 * @param peekScene 覗き込みを確かめるWarden
	 * @param rig 用意するコンポーネントの格納先。ステートがコンポーネントを指すため、呼び出し側が持つ
	 */
	void PrepareSearch(const PeekScene& peekScene, SearchRig& rig)
	{
		rig.context.stateMachine = &rig.stateMachine;
		rig.context.enemyAIBlackBoard = &rig.blackboard;
		rig.context.enemyMover = peekScene.mover;
		rig.context.peekPlanner = peekScene.planner;
		// 捜索が終わったとき巡回へ移るのを、待機から変わったかで見分ける。
		rig.stateMachine.Init(&rig.context, EnemyStateType::Idle);
	}

	/**
	 * @brief 覗き場所の立ち位置の横、歩いて数秒の床の上へWardenを移す
	 * @param peekScene 覗き込みを確かめるWarden
	 * @param plan 覗き場所の計画
	 */
	void PlaceEnemyNearStand(const PeekScene& peekScene, const EnemyPeekPlanner::PeekPlan& plan)
	{
		// 立ち位置から覗き込む向きの右へずらした所に、NavMesh上の点を探す。家具の反対側に置くと回り込む時間がかかるため。
		const Vector3 right = Vector3::Up.Cross(plan.facing);
		Vector3 start;
		Require(NavigationSystem::GetInstance().FindNearestPointWithinExtents(plan.standPosition + right * StartDistance, Vector3(6.0f, 3.0f, 6.0f), start),
			"There must be floor beside the stand position");
		peekScene.enemy->GetTransform()->SetWorldPosition(Vector3(start.x, plan.standPosition.y, start.z));
		peekScene.mover->Stop();
	}

	/**
	 * @brief 描画して、スキニング後の左手首の位置を読み取る
	 * @param peekScene 覗き込みを確かめるWarden
	 * @param renderer 描画に使うRenderer
	 * @return 左手首（hand.Lの付け根）のワールド座標
	 */
	Vector3 DrawAndCaptureWrist(const PeekScene& peekScene, Renderer& renderer)
	{
		peekScene.meshRenderer->Draw(&renderer);
		Matrix hand;
		const Animator* playback = peekScene.meshRenderer->GetOwner()->GetComponent<Animator>();
		Require(playback && playback->TryGetNodeWorldMatrix("hand.L", hand), "Warden must have hand.L");
		return hand.Translation();
	}

	/** @brief 腕のIKを効かせる割合が、手を伸ばす・置く・戻す時刻に合わせて変わることを確かめる */
	void TestContactWeight(const PeekScene& peekScene)
	{
		EnemyPeekPlanner::PeekPlan plan;
		Require(peekScene.planner->TryPlanPeek(*peekScene.bedPoint, plan), "The bed peek point must be ready");
		const EnemyPeekPlanner::PeekClipSlot& clip = plan.clip;
		/** @brief 手が接触する時刻と、その時点のIKの重みを照合する */
		struct ContactCase { float time; float weight; };
		const ContactCase cases[] = {
			{ 0.0f, 0.0f },
			{ clip.reachStartTime, 0.0f },
			{ (clip.reachStartTime + clip.contactTime) * 0.5f, 0.5f },
			{ clip.contactTime, 1.0f },
			{ ContactCheckTime, 1.0f },
			{ clip.releaseTime, 1.0f },
			{ (clip.releaseTime + clip.returnTime) * 0.5f, 0.5f },
			{ clip.returnTime, 0.0f },
			{ clip.returnTime + 1.0f, 0.0f },
		};
		for (const ContactCase& testCase : cases)
		{
			const float weight = EnemyPeekPlanner::CalculateContactWeight(clip, testCase.time);
			Require(std::fabs(weight - testCase.weight) <= 0.001f,
				"Contact weight at " + std::to_string(testCase.time) + "s must be " + std::to_string(testCase.weight) + " but was " + std::to_string(weight));
		}
	}

	/** @brief 行き先が覗き場所から遠ければ、覗き込まずに行き先へ向かうことを確かめる */
	void TestNoPeekAwayFromPoints(const PeekScene& peekScene)
	{
		SearchRig rig;
		PrepareSearch(peekScene, rig);
		// Wardenの足元は、どの覗き場所の反応する範囲からも遠い台所にある。
		rig.blackboard.mLastKnownPlayerPosition = peekScene.enemy->GetTransform()->GetWorldPosition() + Vector3(5.0f, 0.0f, 0.0f);
		StateSearch search(&rig.context);
		search.EnterState();
		Require(search.GetPeekPhase() == PeekAction::Phase::None, "A destination far from every peek point must not start a peek");
		search.ExitState();
	}

	/**
	 * @brief 行き先が覗き場所の近くなら、立ち位置へ歩いて向きを合わせ、クリップを再生しながら手を掌の点へ合わせ、覗き終えたら巡回へ戻ることを確かめる
	 */
	void TestPeekDuringSearch(const PeekScene& peekScene, Renderer& renderer)
	{
		EnemyPeekPlanner::PeekPlan plan;
		Require(peekScene.planner->TryPlanPeek(*peekScene.bedPoint, plan), "The bed peek point must be ready");
		PlaceEnemyNearStand(peekScene, plan);

		SearchRig rig;
		PrepareSearch(peekScene, rig);
		// 最後に見た位置を、ベッドの陰の見る位置にする。
		rig.blackboard.mLastKnownPlayerPosition = plan.lookPosition;
		StateSearch search(&rig.context);
		search.EnterState();
		Require(search.GetPeekPhase() == PeekAction::Phase::Approach, "A destination behind the bed must lead to the peek stand position");
		Require(peekScene.mover->HasPath(), "The enemy must walk to the stand position");

		const std::string peekClip = plan.clip.animationKey;
		const float peekDuration = peekScene.planner->GetPeekDuration(plan);
		bool hasTurned = false;
		bool hasCheckedContact = false;
		float playTime = -1.0f;
		for (float time = 0.0f; time < MaxSimulatedTime; time += FrameTime)
		{
			StepRuntime(peekScene.scene, FrameTime);
			search.UpdateState(FrameTime);

			const PeekAction::Phase phase = search.GetPeekPhase();
			if (phase == PeekAction::Phase::Turn)
			{
				hasTurned = true;
			}
			if (phase == PeekAction::Phase::Play && playTime < 0.0f)
			{
				playTime = 0.0f;
				// クリップを始める時点で、立ち位置に立ち、覗き込む向きを向いていること。
				Vector3 offset = peekScene.enemy->GetTransform()->GetWorldPosition() - plan.standPosition;
				offset.y = 0.0f;
				Vector3 forward = peekScene.enemy->GetTransform()->GetForward();
				forward.y = 0.0f;
				forward.Normalize();
				std::cout << "Peek start: stand offset " << offset.Length() << ", facing dot " << forward.Dot(plan.facing) << '\n';
				Require(offset.Length() <= StandTolerance, "The peek must start at the stand position");
				Require(forward.Dot(plan.facing) >= FacingDotTolerance, "The peek must start facing the peek direction");
				Require(peekScene.planner->GetActivePeek().has_value(), "The planner must hold the active peek while playing");
				continue;
			}
			if (playTime < 0.0f)
			{
				continue;
			}
			playTime += FrameTime;

			// 次のフレームでEnemyAnimatorがクリップを切り替え、ループさせずに再生する。
			if (phase == PeekAction::Phase::Play)
			{
				Require(peekScene.animator->GetCurrentAnimationKey() == peekClip, "The animator must play the peek clip while peeking");
			}

			// 手を家具に置いている時刻に、腕のIKで手首が掌の点へ動いていることを確かめる。
			Animator* playback = peekScene.meshRenderer->GetOwner()->GetComponent<Animator>();
			if (!hasCheckedContact && playback->GetAnimationTime() >= ContactCheckTime)
			{
				hasCheckedContact = true;
				const Vector3 correction = peekScene.planner->CalculateWristCorrection(plan);
				const Vector3 wristWithIK = DrawAndCaptureWrist(peekScene, renderer);
				// 次のフレームに腕の指定を出さず、再生は同じ時刻に保ってアニメーション本来の手首を得る。
				StepRuntime(playback, 0.0f);
				playback->LateUpdateRuntime(FrameTime);
				const Vector3 wristAnimated = DrawAndCaptureWrist(peekScene, renderer);
				Vector3 horizontal = wristWithIK - plan.palmPosition;
				horizontal.y = 0.0f;
				std::cout << "Contact: correction (" << correction.x << ", " << correction.y << ", " << correction.z
					<< "), shift " << (wristWithIK - wristAnimated).Length()
					<< ", wrist-palm horizontal " << horizontal.Length() << ", wrist above palm " << (wristWithIK.y - plan.palmPosition.y) << '\n';
				Require(((wristWithIK - wristAnimated) - correction).Length() <= WristShiftTolerance, "The arm IK must shift the wrist by the wrist correction");
				Require(horizontal.Length() <= WristHorizontalTolerance, "The wrist must reach the palm point horizontally");
			}

			// 覗き終えると、覗き込みの段階が無しに戻る。最後に見た位置の近くは確かめたので、捜索は巡回へ移る。
			// テストの捜索には巡回地点を渡していないため、巡回はすぐ待機へ移り、状態の変化では終わりを捉えられない。
			if (phase == PeekAction::Phase::None)
			{
				break;
			}
		}

		Require(hasTurned, "The enemy must turn toward the peek direction before peeking");
		Require(playTime >= 0.0f, "The peek clip must start");
		Require(hasCheckedContact, "The contact pose must be checked");
		std::cout << "Peek length " << playTime << " (clip " << peekDuration << ")\n";
		Require(std::fabs(playTime - peekDuration) <= 0.1f, "The peek must last as long as the clip");
		Require(!peekScene.planner->GetActivePeek().has_value(), "The active peek must be cleared after peeking");
		// 覗き込みを終えたフレームで、EnemyAnimatorはループする待機・歩きのクリップへ戻る。
		StepRuntime(peekScene.scene, FrameTime);
		Require(peekScene.animator->GetCurrentAnimationKey() != peekClip, "The animator must leave the peek clip after peeking");
		search.ExitState();
	}

	/**
	 * @brief 未確認度で巡回するとき、行き先がベッドの陰なら、回り込まずに覗き込んで確かめ、覗き終えたら別の場所へ向かうことを確かめる
	 *
	 * 巡回の行き先がベッドの陰になるよう、見る位置の反応する範囲の外にあるノードをすべて見たことにして未確認度を0にする。
	 */
	void TestPeekDuringPatrol(const PeekScene& peekScene)
	{
		EnemyPeekPlanner::PeekPlan plan;
		Require(peekScene.planner->TryPlanPeek(*peekScene.bedPoint, plan), "The bed peek point must be ready");

		// 巡回は近すぎる場所（30以内）を行き先に選ばないため、立ち位置から離れた寝室の入口あたりから歩かせる。
		Vector3 start;
		Require(NavigationSystem::GetInstance().FindNearestPointWithinExtents(Vector3(-45.0f, plan.standPosition.y, 40.0f), Vector3(6.0f, 3.0f, 6.0f), start),
			"There must be floor at the bedroom entrance");
		peekScene.enemy->GetTransform()->SetWorldPosition(start);
		peekScene.mover->Stop();

		// ベッドの陰のノード以外は、見たばかりの場所にする。
		const std::vector<AreaAwarenessMap::Node>& nodes = peekScene.awareness->GetMap().GetNodes();
		const float triggerRadius = peekScene.bedPoint->GetTriggerRadius();
		std::vector<int> hiddenNodes;
		for (int index = 0; index < static_cast<int>(nodes.size()); ++index)
		{
			Vector3 toLook = nodes[index].position - plan.lookPosition;
			toLook.y = 0.0f;
			if (toLook.Length() <= triggerRadius)
			{
				hiddenNodes.push_back(index);
				continue;
			}
			peekScene.awareness->MarkVisited(index);
		}
		Require(!hiddenNodes.empty(), "There must be grid nodes behind the bed within the trigger radius");

		SearchRig rig;
		PrepareSearch(peekScene, rig);
		rig.context.areaAwareness = peekScene.awareness;
		StatePatrol patrol(&rig.context);
		patrol.EnterState();
		const int target = patrol.GetTargetNode();
		Require(patrol.IsUnseenPatrol() && std::find(hiddenNodes.begin(), hiddenNodes.end(), target) != hiddenNodes.end(),
			"The patrol must head for a place behind the bed");
		Require(patrol.GetPeekPhase() == PeekAction::Phase::Approach, "A patrol target behind the bed must lead to the peek stand position");

		const std::string peekClip = plan.clip.animationKey;
		bool hasPlayed = false;
		bool hasFinished = false;
		for (float time = 0.0f; time < MaxSimulatedTime * 2.0f; time += FrameTime)
		{
			StepRuntime(peekScene.scene, FrameTime);
			patrol.UpdateState(FrameTime);
			const PeekAction::Phase phase = patrol.GetPeekPhase();
			if (phase == PeekAction::Phase::Play)
			{
				hasPlayed = true;
				// 次のフレームでEnemyAnimatorがクリップを切り替える。
				continue;
			}
			// 覗き終えると、行き先を見た場所として未確認度を0に戻し、別の行き先を選ぶ。
			if (hasPlayed && phase != PeekAction::Phase::Turn)
			{
				hasFinished = true;
				break;
			}
		}
		std::cout << "Patrol peek: target " << target << ", played " << hasPlayed << ", next target " << patrol.GetTargetNode()
			<< ", target unseen " << nodes[target].unseen << '\n';
		Require(hasPlayed, "The patrol must peek over the bed");
		Require(hasFinished, "The patrol peek must finish");
		Require(nodes[target].unseen <= 0.001f, "The peeked place must be marked as seen");
		Require(patrol.GetTargetNode() != target, "After peeking the patrol must move on to another place");
		Require(!peekScene.planner->GetActivePeek().has_value(), "The active peek must be cleared after the patrol peek");
		patrol.ExitState();
	}

	/** @brief 覗き込みの途中で覗き場所が使えなくなったら、覗き込みをやめることを確かめる */
	void TestPeekStopsWhenPointDisabled(const PeekScene& peekScene)
	{
		EnemyPeekPlanner::PeekPlan plan;
		Require(peekScene.planner->TryPlanPeek(*peekScene.bedPoint, plan), "The bed peek point must be ready");
		PlaceEnemyNearStand(peekScene, plan);

		SearchRig rig;
		PrepareSearch(peekScene, rig);
		rig.blackboard.mLastKnownPlayerPosition = plan.lookPosition;
		StateSearch search(&rig.context);
		search.EnterState();

		bool isStopped = false;
		for (float time = 0.0f; time < MaxSimulatedTime; time += FrameTime)
		{
			StepRuntime(peekScene.scene, FrameTime);
			search.UpdateState(FrameTime);
			if (search.GetPeekPhase() == PeekAction::Phase::Play && peekScene.bedPoint->IsPeekEnabled())
			{
				// 家具が壊れた場合と同じく、覗き場所が使えなくなった状態にする。
				peekScene.bedPoint->SetPeekEnabled(false);
				continue;
			}
			if (!peekScene.bedPoint->IsPeekEnabled())
			{
				isStopped = search.GetPeekPhase() == PeekAction::Phase::None;
				break;
			}
		}
		peekScene.bedPoint->SetPeekEnabled(true);
		Require(isStopped, "The peek must stop when the peek point becomes unusable");
		Require(!peekScene.planner->GetActivePeek().has_value(), "The active peek must be cleared when the peek stops");
		search.ExitState();
	}
}

/** @brief 捜索と巡回の行き先を覗き場所から覗き込んで確かめる流れを、AlphaSceneのWardenとベッドで検証する */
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

		const PeekScene peekScene = StartScene();

		constexpr UINT Width = 320;
		constexpr UINT Height = 180;
		HWND window = CreateWindowExW(0, L"STATIC", L"Peek search test", WS_OVERLAPPEDWINDOW, 0, 0, Width, Height, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
		Require(window != nullptr, "Hidden window");
		Renderer renderer;
		Require(SUCCEEDED(renderer.InitWindow(Width, Height, window)), "Window renderer");

		TestContactWeight(peekScene);
		TestNoPeekAwayFromPoints(peekScene);
		TestPeekDuringSearch(peekScene, renderer);
		TestPeekStopsWhenPointDisabled(peekScene);
		TestPeekDuringPatrol(peekScene);

		renderer.UninitWindow();
		DestroyWindow(window);
		manager.RequestStopPlayMode();
		manager.ApplyPendingChanges();
		manager.Uninit();
		std::cout << "PASS: contact weight, no peek away from points, peek during search with arm IK, stop when the point is disabled, peek during unseen patrol\n";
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
