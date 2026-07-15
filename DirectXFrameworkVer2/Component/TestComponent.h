#pragma once
#include "Component.h"
class TestComponent : public Component
{
public:
	TestComponent(GameObject* owner, const int& updateOrder);
	void Update(float deltaTime)override;
};

