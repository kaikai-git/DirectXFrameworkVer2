#pragma once
#include "Component.h"

/**
 * @brief ゲーム全体の流れを管理するクラス
 */
class GameManager : public Component
{
public:
	GameManager(GameObject* owner, const int& updateOrder = 100);

	void Start() override;

};

