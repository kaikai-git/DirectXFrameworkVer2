#include "GameManager.h"
#include "SoundManager.h"
GameManager::GameManager(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
	componentName = "GameManager";
}

void GameManager::Start()
{
	SoundManager::GetInstance().SwitchBGM(BGM_LABEL::TITLE_B);
}
