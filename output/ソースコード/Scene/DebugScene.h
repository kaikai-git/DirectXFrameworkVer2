#pragma once
#include "Scene.h"

/** @brief 敵・操作用プレイヤー・ステージマップと動作確認に必要なカメラ・照明・視認マーカーを配置するシーン */
class DebugScene : public Scene
{
public:
	/** @brief ゲーム操作用の入力へ切り替え、最小構成のDebugSceneデータを指定する */
	DebugScene();
};
