#include "Debugger.h"
#include "Game.h"
#include "Renderer.h"
#include "ResourceManager.h"
#include "SceneManager.h"
#include "TestSupport.h"
#include "WindowManager.h"
#include <crtdbg.h>
#include <iostream>

/** @brief エディタのシーン切り替え前後で更新と描画を行い、Componentの破棄と再生成を検証する */
namespace
{
	/**
	 * @brief SceneListと同じ要求でシーンを順に切り替え、状態の維持とヒープの整合性を確かめる
	 * @param game 実際のフレーム処理を行うゲーム
	 * @param state 切り替え前後で維持するエディタの状態
	 * @details
	 * - 旧シーンを描画してから切り替えを予約し、フレーム末尾で反映する
	 * - 新しいシーンの状態を確認し、切り替え後の最初のフレームを描画する
	 */
	void CheckTransitions(Game& game, EditorState state)
	{
		SceneManager& scenes = SceneManager::GetInstance();
		for (const SceneName next : {SceneName::NPCTestScene, SceneName::Title, SceneName::AlphaScene,
			SceneName::DebugScene, SceneName::ParticleScene, SceneName::AlphaScene})
		{
			game.Update();
			game.Draw();
			scenes.RequestChangeScene(next);
			game.EndFrame();
			Require(scenes.GetCurrentSceneName() == next && scenes.GetEditorState() == state,
				"SceneList transition must keep the editor state");

			game.Update();
			game.Draw();
			game.EndFrame();
			// 生成時の領域不足は次のシーン破棄まで表面化しないため、読み込んだ直後にも調べる。
			Require(_CrtCheckMemory() != 0, "Heap corruption after scene change");
		}
	}
}

/**
 * @brief Debugビルドの実シーンとImGuiを使い、シーン切り替えとStopでの復元を検証する
 * @return 成功なら0、検証失敗なら1
 * @details
 * - 非表示のGameViewとSceneViewを作り、エディタを初期化する
 * - Edit・Play・Pauseの各状態でシーンを切り替え、Stopで元のシーンに戻す
 * - シーンと描画リソースを解放し、終了時のヒープを確認する
 */
int main()
{
	try
	{
		_CrtSetReportMode(_CRT_ASSERT, _CRTDBG_MODE_FILE);
		_CrtSetReportFile(_CRT_ASSERT, _CRTDBG_FILE_STDERR);
		Require(SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)), "COM initialization");
		Require(SUCCEEDED(Renderer::InitDevice()), "D3D initialization");
		WindowManager gameView;
		WindowManager sceneView;
		Require(gameView.MakeWindow({800, 600, "Editor game view", false, false}), "GameView");
		Require(sceneView.MakeWindow({800, 600, "Editor scene view", false, false, true}), "SceneView");
		Debugger& debugger = Debugger::GetInstance();
		debugger.Init(gameView.GetWindowHandle(), Renderer::GetDevice(), Renderer::GetDeviceContext());
		// テスト中にユーザーのウィンドウ配置を読み書きしたり、独立したウィンドウを開いたりしない。
		ImGui::GetIO().IniFilename = nullptr;
		ImGui::GetIO().ConfigFlags &= ~ImGuiConfigFlags_ViewportsEnable;
		SceneManager& scenes = SceneManager::GetInstance();
		{
			Game game({&gameView, &sceneView});
			Require(_CrtCheckMemory() != 0, "Heap corruption after loading the initial scene");
			CheckTransitions(game, EditorState::Edit);
			scenes.RequestEnterPlayMode();
			game.EndFrame();
			CheckTransitions(game, EditorState::Play);
			scenes.RequestPausePlayMode();
			game.EndFrame();
			CheckTransitions(game, EditorState::Pause);
			scenes.RequestStopPlayMode();
			game.EndFrame();
			Require(scenes.IsEditMode() && scenes.GetCurrentSceneName() == SceneName::AlphaScene,
				"Stop must restore AlphaScene");
		}
		scenes.Uninit();
		debugger.Uninit();
		ResourceManager::Clear();
		sceneView.UninitWindow();
		gameView.UninitWindow();
		Renderer::UninitDevice();
		Require(_CrtCheckMemory() != 0, "Heap corruption during shutdown");
		CoUninitialize();
		std::cout << "PASS: editor scene transitions in Edit, Play and Pause, Stop and shutdown" << std::endl;
		std::_Exit(0);
	}
	catch (const std::exception& error)
	{
		std::cerr << "FAIL: " << error.what() << std::endl;
		std::_Exit(1);
	}
}
