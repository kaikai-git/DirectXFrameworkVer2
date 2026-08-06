#include "Game.h"
#include "DebugInput.h"
#include "SceneManager.h"
#include "Debugger.h"
#include "CameraComponent.h"
#include "GameObject.h"
#include "Asset/AssetRegistry.h"
#include "DebugDraw.h"

#include <chrono>
Game::Game(std::vector<WindowManager*> _windowManagers)
{
    AssetRegistry::GetInstance().Initialize("assets");
    SceneManager::GetInstance().SetWindowManager(_windowManagers);

    SceneManager::GetInstance().RequestChangeScene(TEST);   //シーンの指定
    SceneManager::GetInstance().ApplyPendingSceneChange();  //最初のみ即時反映

	DebugInput::Create();
    inputSystem.Init();

    windowManagers = _windowManagers;
}

void Game::Update()
{
    //入力更新
    DebugInput::Update();       //デバッグ用簡易入力
    inputSystem.Update();


    const auto frameStart = std::chrono::steady_clock::now();

    //前回のUpdate開始から今回のUpdate開始までの経過時間
    float deltaTime =std::chrono::duration<float>(frameStart - previousFrameTime).count();

    previousFrameTime = frameStart;

    //ブレークポイントやウィンドウ移動などで、
    // 極端に大きい値になるのを防ぐ
    deltaTime = (std::min)(deltaTime, 0.1f);

    Debugger::GetInstance().RecordFrameStart();

    const auto updateStart = std::chrono::steady_clock::now();

    SceneManager::GetInstance().GetCurrentScene()->Update(deltaTime);

    const float updateTimeMs = std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - updateStart).count();
    Debugger::GetInstance().RecordUpdateTime(updateTimeMs);     //Update処理にかかった時間を送る
}

void Game::Draw()
{
    const auto drawStart = std::chrono::steady_clock::now();    //Drawが始まった時間を取得

    for (auto& w : windowManagers)
    {
        auto& renderer = w->GetRenderer();

        renderer.DrawStart();

        Scene* scene = SceneManager::GetInstance().GetCurrentScene();

        //カメラの行列を各ウィンドウにセット
        if (w->GetTargetCamera())
        {
            w->GetTargetCamera()->SetCamera(&renderer);
        }

        Debugger::GetInstance().BeginFrame();

        //描画処理
        if (auto* scene = SceneManager::GetInstance().GetCurrentScene()) 
        {
            scene->Draw(&renderer);


            //Physicsなどが予約した一時的なデバッグ線をまとめて描画する。
            DebugDraw::DrawDebug(&renderer);
        }

        Debugger::GetInstance().EndFrame();
        renderer.DrawEnd();
    }

    const float drawTimeMs = std::chrono::duration<float, std::milli>( std::chrono::steady_clock::now() - drawStart).count();   //Draw処理にかかった時間を取得
    Debugger::GetInstance().RecordDrawTime(drawTimeMs);      //Draw処理にかかった時間を送る
}

void Game::EndFrame()
{
    SceneManager::GetInstance().ApplyPendingSceneChange();  //シーン変更依頼があった時に処理する
}

Game::~Game()
{
	DebugInput::Release();
    inputSystem.Uninit();

}
