#include "Game.h"
#include "DebugInput.h"
#include "SceneManager.h"
#include "Debugger.h"
#include "CameraComponent.h"
#include "GameObject.h"
Game::Game(std::vector<WindowManager*> _windowManagers)
{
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
        Debugger::GetInstance().BeginFrame();

        //ウィンドウごとのカメラの処理結構やばいのでなんとかしたい
        CameraComponent* activeCamera = nullptr;
        Scene* scene = SceneManager::GetInstance().GetCurrentScene();
        if (w->GetWindowName() == "test")
        {
            activeCamera = scene->FindGameObject("Camera")->GetComponent<CameraComponent>();
        }
        else {
            activeCamera = scene->FindGameObject("Camera2")->GetComponent<CameraComponent>();
        }

        //カメラの行列を各ウィンドウにセット
        if (activeCamera) 
        {
            activeCamera->SetCamera(&renderer);
        }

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