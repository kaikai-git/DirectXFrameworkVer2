#include "Game.h"
#include "DebugInput.h"
#include "SceneManager.h"
#include "Debugger.h"
#include "CameraComponent.h"
#include "GameObject.h"
Game::Game(std::vector<WindowManager*> _windowManagers)
{
    SceneManager::GetInstance().SetWindowManager(_windowManagers);
    SceneManager::GetInstance().RequestChangeScene(TEST);          //シーンの指定

	DebugInput::Create();
    windowManagers = _windowManagers;
}

void Game::Update()
{
    DebugInput::Update();
    SceneManager::GetInstance().GetCurrentScene()->Update(0.016f);

}

void Game::Draw()
{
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
        }

        Debugger::GetInstance().EndFrame();
        renderer.DrawEnd();
    }
}

Game::~Game()
{
	DebugInput::Release();
}