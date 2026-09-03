#include "TestScene.h"
#include "TestObject.h"
#include "Camera.h"
#include "Camera2.h"
#include "TestObject2.h"
#include "InputAction.h"

TestScene::TestScene()
{
	InputAction::ChangeActionMap(PLAYER);
	sceneJsonPath = "Json/TestScene.json";


}

