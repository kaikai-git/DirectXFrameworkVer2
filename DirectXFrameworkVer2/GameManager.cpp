#include "GameManager.h"
#include "SoundManager.h"
GameManager::GameManager(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
}

void GameManager::Start()
{
	SoundManager::GetInstance().SwitchBGM(BGM_LABEL::TITLE_B);
}
