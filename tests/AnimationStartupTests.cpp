#include "ComponentFactory.h"
#include "Game.h"
#include "GameObject.h"
#include "SceneManager.h"
#include "SkeletalMeshRenderer.h"
#include "TestSupport.h"
#include <chrono>
#include <iostream>

/**
 * @brief 本番のゲームループでタイトルからロードを通り、AlphaSceneの初回描画で敵の頭まで評価されたことを確かめる
 * @details
 * - 構成ごとの初期シーンを開き、タイトルをPlayで描画する
 * - ステージへのロードを要求し、完了まで描画とフレーム末処理を繰り返す
 * - 最初のゲーム画面を描画し、カメラと敵の描画済み姿勢を確認する
 * @return シーン遷移と最初の描画が完了した場合は0
 */
int main()
{
	try
	{
		Require(SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)), "COM initialization");
		Require(SUCCEEDED(Renderer::InitDevice()), "D3D initialization");
		ComponentFactory::RegisterComponents();
		WindowManager window;
		Require(window.MakeWindow({320, 180, "Animation startup test", false, WindowType::Game}), "GameView");
		ShowWindow(window.GetWindowHandle(), SW_HIDE);
		auto& scenes = SceneManager::GetInstance();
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
		const auto deadline = std::chrono::steady_clock::now() + std::chrono::minutes(10);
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
		auto* enemy = scenes.GetCurrentScene()->FindGameObject("Enemy");
		Require(enemy && window.GetTargetCamera(), "AlphaScene enemy and GameView camera");
		auto* skin = enemy->GetComponent<SkeletalMeshRenderer>();
		DirectX::SimpleMath::Matrix head;
		Require(skin && skin->TryGetNodeWorldMatrix("head", head), "AlphaScene first draw");
		game.EndFrame();
		scenes.Uninit();
		window.UninitWindow();
		std::cout << "PASS: Title -> LoadingScene -> AlphaScene first draw" << std::endl;
		std::_Exit(0);
	}
	catch (const std::exception& error)
	{
		std::cerr << "FAIL: " << error.what() << std::endl;
		std::_Exit(1);
	}
}
