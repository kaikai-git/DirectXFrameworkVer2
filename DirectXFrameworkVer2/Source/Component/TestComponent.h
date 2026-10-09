#pragma once
#include "Component.h"
class TestComponent : public Component
{
	DECLARE_COMPONENT(TestComponent)

public:
	TestComponent(GameObject* owner, const int& updateOrder = 100);
	void UpdateRuntime(float deltaTime)override;
};

