#include "DebugScene.h"
#include "InputAction.h"

DebugScene::DebugScene()
{
	InputAction::ChangeActionMap(ActionMap::Player);
	mSceneJsonPath = "Json/DebugScene.json";
}
