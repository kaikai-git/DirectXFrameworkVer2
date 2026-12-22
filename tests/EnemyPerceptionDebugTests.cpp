#include "ComponentFactory.h"
#include "SceneManager.h"
#include "Renderer.h"
#include "GameObject.h"
#include "Transform.h"
#include "Asset/AssetRegistry.h"
#include "Enemy/EnemyAIController.h"
#include "Enemy/EnemyVision.h"
#include "Enemy/EnemyHearing.h"
#include "SoundDataBase.h"
#include "SoundEventSystem.h"
#include "System/Debug/EnemyPerceptionDebugSettings.h"
#include "TestSupport.h"
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include "RuntimeTestSupport.h"

namespace
{
	/**
	 * @brief 視覚Componentと、その結果をBlackboardへ集約するAIを、更新順どおりに1フレーム進める
	 * @param vision 視覚Component
	 * @param ai Blackboardを持つAI
	 * @param deltaTime 経過時間
	 */
	void StepPerception(EnemyVision* vision, EnemyAIController* ai, float deltaTime)
	{
		StepRuntime(vision, deltaTime);
		StepRuntime(ai, deltaTime);
	}

	/**
	 * @brief 敵の足元で、ゲームに影響する音を1回鳴らす
	 * @param enemy 音を聞かせる敵
	 */
	void EmitSoundAt(GameObject* enemy)
	{
		SoundEmitRequest chime{};
		// 距離で聞こえなくなることと区別するため、敵と同じ位置で鳴らす。
		chime.position = enemy->GetTransform()->GetWorldPosition();
		chime.seLabel = SELabel::ClockChime;
		SoundEventSystem::GetInstance().Emit(chime);
	}

	/**
	 * @brief 敵が初めてプレイヤーを見たときも、視覚を再び有効にしたときも、即座に追跡を始めることを確認する
	 * @param enemy DebugSceneの敵
	 * @details
	 * - 経過時間を与えずに視覚とAIを更新し、最初の視認で追跡が始まることを確認する
	 * - 視覚を無効にし、視線の計算は続いたまま敵が捜索に移ることを確認する
	 * - 視覚を有効に戻し、同時に聞いた物音より再発見を優先することを確認する
	 */
	void TestVisionBlocked(GameObject* enemy)
	{
		EnemyVision* vision = enemy->GetComponent<EnemyVision>();
		EnemyAIController* ai = enemy->GetComponent<EnemyAIController>();
		Require(vision && ai, "Enemy must have vision and AI");

		// DebugSceneの初期配置では、敵の視界にプレイヤーが入っている。
		StepPerception(vision, ai, 0.0f);
		Require(vision->CanSeeTarget() && ai->GetBlackBoard().mCanSeePlayer, "Enemy must see the player before blocking vision");
		Require(ai->GetCurrentState() == EnemyStateType::Chase, "Enemy must chase on the first visible frame");

		EnemyPerceptionDebugSettings::SetPlayerVisionBlocked(true);
		StepPerception(vision, ai, 0.5f);
		Require(vision->CanSeeTarget(), "Vision component must keep its raw result so the debug rays stay meaningful");
		Require(!ai->GetBlackBoard().mCanSeePlayer && ai->GetBlackBoard().GetVisibility() == 0.0f,
			"Blackboard must treat the player as unseen while vision is blocked (canSee=" +
			std::to_string(ai->GetBlackBoard().mCanSeePlayer) + ", visibility=" +
			std::to_string(ai->GetBlackBoard().GetVisibility()) + ", blocked=" +
			std::to_string(EnemyPerceptionDebugSettings::IsPlayerVisionBlocked()) + ")");
		Require(ai->GetCurrentState() == EnemyStateType::Search, "Enemy must search after losing sight of the player");

		EnemyPerceptionDebugSettings::SetPlayerVisionBlocked(false);
		EmitSoundAt(enemy);
		StepPerception(vision, ai, 0.0f);
		Require(ai->GetBlackBoard().mCanSeePlayer && ai->GetBlackBoard().mHeardSound, "Sight and sound must coincide");
		Require(ai->GetCurrentState() == EnemyStateType::Chase, "Enemy must immediately resume chase over investigating sound");
	}

	/**
	 * @brief 聴覚を無効にすると全ての音を無視し、解除後に無効中の古い音へ反応しないことを確認する
	 * @param enemy DebugSceneの敵
	 */
	void TestHearingMuted(GameObject* enemy)
	{
		EnemyVision* vision = enemy->GetComponent<EnemyVision>();
		EnemyAIController* ai = enemy->GetComponent<EnemyAIController>();
		Require(enemy->GetComponent<EnemyHearing>(), "Enemy must have hearing");

		EmitSoundAt(enemy);
		StepPerception(vision, ai, 0.0f);
		Require(ai->GetBlackBoard().mHeardSound, "Enemy must hear a nearby sound before muting");

		EnemyPerceptionDebugSettings::SetHearingMuted(true);
		EmitSoundAt(enemy);
		StepPerception(vision, ai, 0.0f);
		Require(!ai->GetBlackBoard().mHeardSound, "Enemy must ignore sounds while hearing is muted");

		EnemyPerceptionDebugSettings::SetHearingMuted(false);
		StepPerception(vision, ai, 0.0f);
		Require(!ai->GetBlackBoard().mHeardSound, "Sounds emitted while muted must not be heard after unmuting");

		EmitSoundAt(enemy);
		StepPerception(vision, ai, 0.0f);
		Require(ai->GetBlackBoard().mHeardSound, "Enemy must hear new sounds after unmuting");
	}
}

/** @brief デバッグ用の視覚・聴覚の無効化が、DebugSceneの敵に正しく効くことを検証する @return 成功なら0、失敗なら1 */
int main()
{
	const std::filesystem::path projectDir = std::filesystem::current_path();
	SceneManager& manager = SceneManager::GetInstance();
	try
	{
		Require(SUCCEEDED(Renderer::InitDevice()), "D3D initialization failed");
		ComponentFactory::RegisterComponents();
		AssetRegistry::GetInstance().Init(projectDir / "assets");
		SoundDataBase::GetInstance().Init(projectDir / "assets/Sound/SoundDatabase.json");
		Require(SoundDataBase::GetInstance().GetDefinition(SELabel::ClockChime).affectsGameplay,
			"Clock chime must reach enemies so it can be used to test hearing");
		Require(!EnemyPerceptionDebugSettings::IsPlayerVisionBlocked() && !EnemyPerceptionDebugSettings::IsHearingMuted(),
			"Perception debug settings must start disabled");

		manager.RequestChangeScene(SceneName::DebugScene);
		manager.ApplyPendingChanges();
		Scene* scene = manager.GetCurrentScene();
		scene->StartEditor();
		manager.RequestEnterPlayMode();
		manager.ApplyPendingChanges();
		Require(manager.IsSimulationRunning(), "DebugScene must start gameplay");

		GameObject* enemy = scene->FindGameObject("Enemy");
		Require(enemy != nullptr, "DebugScene must contain the enemy");
		TestVisionBlocked(enemy);
		TestHearingMuted(enemy);

		SoundEventSystem::GetInstance().Clear();
		manager.Uninit();
		std::cout << "PASS: blocking enemy vision keeps raw rays but hides the player, muting hearing ignores all sounds without stale reactions\n";
		return 0;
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
