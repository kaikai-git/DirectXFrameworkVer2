#include "DebugScene.h"
#include "InputAction.h"

DebugScene::DebugScene()
{
	InputAction::ChangeActionMap(PLAYER);
	sceneJsonPath = "Json/DebugScene.json";
}
