#include "TitleManager.h"
#include "InputAction.h"
#include "SoundManager.h"
TitleManager::TitleManager(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
}

void TitleManager::StartRuntime()
{
	InputAction::ChangeActionMap(ActionMap::UI);
	SoundManager::GetInstance().SwitchBGM(BGMLabel::TitleA);
}
