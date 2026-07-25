#pragma once
#include "Component.h"

class Transform;

/**
	* @brief  プレイヤーの移動を扱うクラス
	*/
class PlayerMover : public Component
{

public :
	PlayerMover(GameObject* owner, const int& updateOrder = 1);
	void Start()override;
	void Update(float deltaTime)override;
	void DebugComponent()override;

private: 
	float moveSpeed = 3.0f;
	Transform* transform = nullptr;
};


