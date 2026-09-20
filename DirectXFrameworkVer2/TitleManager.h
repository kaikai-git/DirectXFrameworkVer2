#pragma once
#include "Component.h"
class TitleManager : public Component
{
public:
	TitleManager(GameObject* owner, const int& updateOrder = 100);

	void Start() override;
};

