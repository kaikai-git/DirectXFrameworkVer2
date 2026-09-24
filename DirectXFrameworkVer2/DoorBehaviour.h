#pragma once
#include "Component.h"
#include "IInteracted.h"
#include "Transform.h"
/**
 * @brief ドアの開閉を行う。開き具合によって音の軋みを出してNPCを誘導
 */
class DoorBehaviour : public Component, public IInteracted
{
	DECLARE_COMPONENT(DoorBehaviour)
public:
	DoorBehaviour(GameObject* owner, const int& updateOrder = 100);
	void Start()override;
	void OnInteracted()override;

private:
	float currentOpenAngle = 0.0f;
	Transform* mTransform = nullptr;
	const float MAX_OPEN_ANGLE = 180.0f;
};

