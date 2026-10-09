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

	void StartRuntime() override;

};

