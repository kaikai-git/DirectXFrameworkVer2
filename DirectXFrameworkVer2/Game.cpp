#include "Game.h"
#include "DebugInput.h"
#include "SceneManager.h"

Game::Game(std::vector<WindowManager*> _windowManagers)
{
    SceneManager::GetInstance().RequestChangeScene(TEST);          //ƒV[ƒ“‚ÌŽw’è

	DebugInput::Create();
    windowManagers = _windowManagers;
}

void Game::Update()
{
    for (auto& w : windowManagers)
    {
        w->Update();
    }
   
}

void Game::Draw()
{
    for (auto& w : windowManagers)
    {
        w->Draw();
    }
}

Game::~Game()
{
	DebugInput::Release();
}