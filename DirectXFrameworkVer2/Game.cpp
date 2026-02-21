#include "Game.h"
#include "DebugInput.h"
#include "SceneManager.h"
#include "Debugger.h"

Game::Game(std::vector<WindowManager*> _windowManagers)
{
    SceneManager::GetInstance().RequestChangeScene(TEST);          //ƒV[ƒ“‚ÌŽw’è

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