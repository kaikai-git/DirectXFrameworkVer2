#include "AI/EnemyAIBlackBoard.h"
#include "AI/EnemyAIContext.h"
#include "AI/EnemyStateMachine.h"
#include "Asset/AssetRegistry.h"
#include "ComponentFactory.h"
#include "Enemy/EnemyMover.h"
#include "GameObject.h"
#include "Renderer.h"
#include "SceneManager.h"
#include "SoundDataBase.h"
#include "SoundManager.h"
#include "EngineTestSupport.h"
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>

namespace
{
	/**
	 * @brief 発見音の定義が、追加した音源と演出音としての設定で読み込まれていることを確かめる
	 */
	void TestDefinition()
	{
		Require(std::string(EnumUtility::GetName(SELabel::Discovery)) == "Discovery", "Discovery must have a label name");
		Require(FindSELabel("Discovery") == SELabel::Discovery, "Discovery must be found by name");

		const SoundData& definition = SoundDataBase::GetInstance().GetDefinition(SELabel::Discovery);
		Require(definition.assetKey == "SE_Discavary", "Discovery must use SE_Discavary");
		Require(!definition.loop && !definition.affectsGameplay, "Discovery must be a one-shot presentation sound");
		Require(!AssetRegistry::GetInstance().GetSoundPath("SE_Discavary").empty(), "SE_Discavary must be registered as a sound asset");
	}

	/**
	 * @brief 追跡の開始で発見音が鳴り、攻撃からの復帰では鳴らし直さず、見失った後の再発見では鳴ることを確かめる
	 *
	 * 実際のXAudio2で再生するため、24bit・96kHzのWAVからVoiceを作れることも同時に確かめる。
	 */
	void TestChaseStates(const std::filesystem::path& projectDir)
	{
		OpenEmptyScene(projectDir, projectDir.parent_path() / "x64/DiscoverySoundTests/fixture", SceneName::DebugScene);

		// NavMeshAgentが無いEnemyMoverは経路を設定せずに戻るため、ステートの遷移と音だけを確かめられる。
		GameObject* enemy = GameObject::Instantiate("Enemy");
		EnemyMover* mover = enemy->AddComponent<EnemyMover>();
		EnemyAIBlackBoard blackboard;
		EnemyStateMachine stateMachine;
		EnemyAIContext context;
		context.stateMachine = &stateMachine;
		context.enemyAIBlackBoard = &blackboard;
		context.enemyMover = mover;
		stateMachine.Init(&context, EnemyStateType::Idle);

		SoundManager& sound = SoundManager::GetInstance();
		Require(!sound.IsSEPlaying(SELabel::Discovery, enemy), "Discovery must not play before the chase");

		stateMachine.ChangeState(EnemyStateType::Chase);
		Require(sound.IsSEPlaying(SELabel::Discovery, enemy), "Starting the chase must play the discovery sound");

		// 攻撃して追跡へ戻るのは同じ発見の続きなので、音が鳴り終わっていても鳴らし直さない。
		stateMachine.ChangeState(EnemyStateType::Attack);
		sound.StopSE(SELabel::Discovery, enemy);
		stateMachine.ChangeState(EnemyStateType::Chase);
		Require(!sound.IsSEPlaying(SELabel::Discovery, enemy), "Returning from an attack must not replay the discovery sound");

		// 見失ってから再び見つけた場合は新しい発見なので鳴らす。
		stateMachine.ChangeState(EnemyStateType::Search);
		stateMachine.ChangeState(EnemyStateType::Chase);
		Require(sound.IsSEPlaying(SELabel::Discovery, enemy), "Finding the player again must play the discovery sound");

		// 攻撃からの復帰を覚えた状態は一度で消え、その後の再発見では鳴る。
		stateMachine.ChangeState(EnemyStateType::Attack);
		stateMachine.ChangeState(EnemyStateType::Chase);
		sound.StopSE(SELabel::Discovery, enemy);
		stateMachine.ChangeState(EnemyStateType::Search);
		stateMachine.ChangeState(EnemyStateType::Chase);
		Require(sound.IsSEPlaying(SELabel::Discovery, enemy), "Rediscovery after an attack must still play the discovery sound");

		sound.StopSE(SELabel::Discovery, enemy);
	}
}

/** @brief 敵の発見時に、BGMの切り替えではなく発見音が鳴ることを検証する */
int main()
{
	const std::filesystem::path projectDir = std::filesystem::current_path();
	SceneManager& manager = SceneManager::GetInstance();
	try
	{
		Require(SUCCEEDED(Renderer::InitDevice()), "D3D initialization failed");
		ComponentFactory::RegisterComponents();
		AssetRegistry::GetInstance().Init(projectDir / "assets");
		// SoundManagerは最初の利用時に全SEを読み込むため、その前に定義を読み込んでおく。
		SoundDataBase::GetInstance().Init(projectDir / "assets/Sound/SoundDatabase.json");

		TestDefinition();
		TestChaseStates(projectDir);

		manager.Uninit();
		std::cout << "PASS: discovery sound definition, playback, attack resume, rediscovery\n";
		std::cout.flush();
		std::_Exit(0);
	}
	catch (const std::exception& error)
	{
		manager.Uninit();
		std::filesystem::current_path(projectDir);
		std::cerr << "FAIL: " << error.what() << '\n';
		std::cerr.flush();
		std::_Exit(1);
	}
}
