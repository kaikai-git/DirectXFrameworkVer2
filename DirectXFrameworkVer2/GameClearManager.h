#pragma once
#include "Component.h"
class GameClearManager : public Component
{
	DECLARE_COMPONENT(GameClearManager)

public:
	GameClearManager(GameObject* owner, const int& updateOrder = 100);

	void StartRuntime() override;
	
	void UpdateRuntime(float deltaTime) override;
};

