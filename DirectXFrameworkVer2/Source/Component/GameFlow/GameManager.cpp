#include "GameManager.h"
#include "SoundManager.h"
GameManager::GameManager(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
}

void GameManager::StartRuntime()
{
	SoundManager::GetInstance().SwitchBGM(BGMLabel::Environment);
}
