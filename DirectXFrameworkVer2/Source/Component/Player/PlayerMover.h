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
	void LoadComponent(const nlohmann::json& compJson)override;       //コンポーネント情報の読み込み
	nlohmann::json SaveComponent()override;							  //コンポーネント情報の保存private: 
	float moveSpeed = 3.0f;
	Transform* transform = nullptr;
};


