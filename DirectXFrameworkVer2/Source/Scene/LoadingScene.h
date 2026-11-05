#pragma once
#include "Scene.h"

/**
 * @brief 次のシーンを読み込む間だけ表示するシーン
 *
 * 見た目はJson/LoadingScene.jsonに持たせ、他のシーンと同じようにエディタで編集できるようにする。
 */
class LoadingScene : public Scene
{
public:
	LoadingScene();
};
