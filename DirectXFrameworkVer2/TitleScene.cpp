#include "TitleScene.h"
#include "InputAction.h"

TitleScene::TitleScene()
{
	InputAction::ChangeActionMap(UI);
	sceneJsonPath = "Json/TitleScene.json";
}
