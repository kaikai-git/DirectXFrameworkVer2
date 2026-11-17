#pragma once
#include "Component.h"

/**
 * @brief タイトル全体の流れを管理するコンポーネント
 * 
 */
class TitleManager : public Component
{
	DECLARE_COMPONENT(TitleManager)

public:
	TitleManager(GameObject* owner, int updateOrder = 100);

	void StartRuntime() override;
};

