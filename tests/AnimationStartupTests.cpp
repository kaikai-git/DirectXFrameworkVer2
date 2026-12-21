#include "Animation/Animator.h"
#include "BreakableTableBehaviour.h"
#include "ComponentFactory.h"
#include "Enemy/EnemyAIController.h"
#include "Enemy/EnemyMover.h"
#include "Game.h"
#include "GameObject.h"
#include "SceneManager.h"
#include "NavMeshAgent.h"
#include "PlayerMover.h"
#include "Transform.h"
#include "TestSupport.h"
#include <chrono>
#include <iostream>

namespace
{
	/**
	 * @brief 読み込んだ AlphaScene の Warden が最初の攻撃で台所の机を壊せることを確かめる
	 * @details
	 * - 敵とプレイヤーを机の両側に置き、巡回から追跡に入る条件をそろえる
	 * - 本番のゲームループで進め、Warden の攻撃クリップと机の破壊を確認する
	 * @param game 更新と描画を実行するゲーム
	 * @param scene 読み込んだ AlphaScene
	 * @param enemy 配布シーンの Warden
	 */
	void TestFirstWardenAttack(Game& game, Scene& scene, GameObject& enemy)
	{
		using DirectX::SimpleMath::Vector3;
		EnemyAIController* ai = enemy.GetComponent<EnemyAIController>();
		const Animator* animator = enemy.GetComponent<Animator>();
		EnemyMover* mover = enemy.GetComponent<EnemyMover>();
		NavMeshAgent* agent = enemy.GetComponent<NavMeshAgent>();
		GameObject* player = scene.FindGameObjectWithTag(Tag::Player);
		PlayerMover* playerMover = player ? player->GetComponent<PlayerMover>() : nullptr;
		GameObject* table = scene.FindGameObject("Table");
		const BreakableTableBehaviour* breakable = table ? table->GetComponent<BreakableTableBehaviour>() : nullptr;
		Require(ai && animator && mover && agent && playerMover && breakable && breakable->CanBreak(),
			"AlphaScene kitchen attack components");

		// 机を狙える台所の両側へ置き、経路移動やプレイヤー操作で位置がずれないようにする。
		enemy.GetTransform()->SetWorldPosition(Vector3(71.691f, -9.948158f, 128.981f));
		const Vector3 playerPosition(71.691f, -9.948158f, 160.981f);
		enemy.GetTransform()->LookAt(playerPosition);
		player->GetTransform()->SetWorldPosition(playerPosition);
		mover->SetEnabled(false);
		agent->SetEnabled(false);
		playerMover->SetEnabled(false);
		ai->ForcePatrol();

		bool evaluatedAttack = false;
		const std::chrono::time_point<std::chrono::steady_clock, std::chrono::nanoseconds> deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
		while (breakable->CanBreak() && std::chrono::steady_clock::now() < deadline)
		{
			game.Update();
			const std::optional<PosedClipTime>& pose = animator->GetPoseRecord().currentClipTime;
			evaluatedAttack |= ai->GetCurrentState() == EnemyStateType::Attack &&
				pose && pose->clipKey == "Warden_Player_Overhead_v26" && !pose->isLooping;
			game.Draw();
			game.EndFrame();
		}
		Require(evaluatedAttack, "Warden must enter its first attack and publish the non-looping pose");
		Require(!breakable->CanBreak(), "The first downswing must break the kitchen table");
	}
}

/**
 * @brief 本番のゲームループでタイトルからロードを通り、AlphaSceneの初回描画と Warden の最初の攻撃を確かめる
 * @details
 * - 構成ごとの初期シーンを開き、タイトルをPlayで描画する
 * - ステージへのロードを要求し、完了まで描画とフレーム末処理を繰り返す
 * - 最初のゲーム画面を描画し、頭のポーズが計算されたことと最初の攻撃を確認する
 * @return シーン遷移と最初の攻撃が完了した場合は0
 */
int main()
{
	try
	{
		Require(SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)), "COM initialization");
		Require(SUCCEEDED(Renderer::InitDevice()), "D3D initialization");
		ComponentFactory::RegisterComponents();
		WindowManager window;
		Require(window.MakeWindow({320, 180, "Animation startup test", false}), "GameView");
		ShowWindow(window.GetWindowHandle(), SW_HIDE);
		SceneManager& scenes = SceneManager::GetInstance();
		Game game({&window});
#ifdef _DEBUG
		// Debugの初期シーンは編集用のAlphaScene。タイトルを開いてPlayに入るエディターと同じ要求を使う。
		Require(scenes.IsEditMode() && scenes.GetCurrentSceneName() == SceneName::AlphaScene, "Debug startup scene");
		scenes.RequestChangeScene(SceneName::Title);
		scenes.RequestEnterPlayMode();
		game.EndFrame();
#endif
		Require(scenes.IsSimulationRunning() && scenes.GetCurrentSceneName() == SceneName::Title, "Title in Play");
		game.Update();
		game.Draw();
		game.EndFrame();
		// タイトルの開始ボタンがフェード完了時に発行する要求から、実際の非同期ロードを通す。
		scenes.RequestChangeSceneWithLoading(SceneName::AlphaScene);
		game.EndFrame();
		Require(scenes.IsSceneLoading() && scenes.GetCurrentSceneName() == SceneName::LoadingScene, "Loading screen");
		const std::chrono::time_point<std::chrono::steady_clock, std::chrono::nanoseconds> deadline = std::chrono::steady_clock::now() + std::chrono::minutes(10);
		while (scenes.GetCurrentSceneName() == SceneName::LoadingScene)
		{
			Require(std::chrono::steady_clock::now() < deadline, "Loading timeout");
			game.Update();
			game.Draw();
			game.EndFrame();
		}
		Require(!scenes.IsSceneLoading() && scenes.GetCurrentSceneName() == SceneName::AlphaScene, "AlphaScene");
		game.Update();
		game.Draw();
		GameObject* enemy = scenes.GetCurrentScene()->FindGameObject("Enemy");
		Require(enemy && window.GetGameCamera(), "AlphaScene enemy and GameView camera");
		const Animator* animator = enemy->GetComponent<Animator>();
		DirectX::SimpleMath::Matrix head;
		Require(animator && animator->TryGetNodeWorldMatrix("head", head), "AlphaScene first draw");
		game.EndFrame();
		TestFirstWardenAttack(game, *scenes.GetCurrentScene(), *enemy);
		scenes.Uninit();
		window.UninitWindow();
		std::cout << "PASS: Title -> LoadingScene -> AlphaScene first draw -> Warden first attack" << std::endl;
		std::_Exit(0);
	}
	catch (const std::exception& error)
	{
		std::cerr << "FAIL: " << error.what() << std::endl;
		std::_Exit(1);
	}
}
