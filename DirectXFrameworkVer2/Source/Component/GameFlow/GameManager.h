#pragma once
#include "Component.h"

/**
 * @brief ゲーム全体の流れを管理するクラス
 */
class GameManager : public Component
{
	DECLARE_COMPONENT(GameManager)

public:
	GameManager(GameObject* owner, const int& updateOrder = 100);

	/**
	 * @brief ゲーム中のBGMを流し始める
	 *
	 * Edit中にシーンを開いただけでは鳴らさないよう、Play開始時にだけ再生する。
	 */
	void StartRuntime() override;

private:
	float mBGMFadeInDuration = 3.0f;	//ゲーム中のBGMが無音から通常音量になるまでの秒数
};
