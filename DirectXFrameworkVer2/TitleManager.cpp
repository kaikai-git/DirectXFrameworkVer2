#include "TitleManager.h"
#include "InputAction.h"
#include "SoundManager.h"
TitleManager::TitleManager(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
}

void TitleManager::StartRuntime()
{
	InputAction::ChangeActionMap(UI);
	SoundManager::GetInstance().SwitchBGM(BGM_LABEL::TITLE_A);
}
