#include "AlphaScene.h"
#include "InputAction.h"

AlphaScene::AlphaScene()
{
	// タイトル画面などUI操作用の入力割り当てから遷移してきても、ゲーム中の操作を受け付けるようにする。
	InputAction::ChangeActionMap(ActionMap::Player);
	mSceneJsonPath = "Json/AlphaScene.json";
}
