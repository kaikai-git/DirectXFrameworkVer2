#include "NPCTestScene.h"
#include "InputAction.h"

NPCTestScene::NPCTestScene()
{
	// SceneListのボタンからUI操作用の入力割り当てのシーンを経て切り替えた場合も、プレイヤーを操作できるようにする。
	InputAction::ChangeActionMap(ActionMap::Player);
	mSceneJsonPath = "Json/NPCTestScene.json";
}
