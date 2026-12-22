#include "ParticleScene.h"
#include "InputAction.h"

ParticleScene::ParticleScene()
{
	// 視点を操作するプレイヤーがいないため、ゲーム操作用の入力割り当てでマウスを取られないようにする。
	InputAction::ChangeActionMap(ActionMap::UI);
	mSceneJsonPath = "Json/ParticleScene.json";
}
