#pragma once
#include "Component.h"

class Transform;

/**
 * @brief 敵の移動を扱うクラス
 */
class EnemyMover : public Component
{
public:
	EnemyMover(GameObject* owner, const int& updateOrder = 1);
	void Start()override;
	void Update(float deltaTime)override;

	void DebugComponent()override;
	void LoadComponent(const nlohmann::json& compJson)override;       //コンポーネント情報の読み込み
	nlohmann::json SaveComponent()override;							  //コンポーネント情報の保存

private:
	float enemyWalkSpeed = 5.0f;
	Transform* transform;
	void Move(float deltaTime);

	
};

