#pragma once
#include "Component.h"

/**
 * @brief 敵の視線判定に使用するマーカーコライダーを扱う
 */
class PlayerColliderMarker : public Component
{
public:
	PlayerColliderMarker(GameObject* owner, const int& updateOrder = 1);
	void CollectCollider();	//このマーカーオブジェクトについているコライダー（マーカーの情報を取得)

	void DebugComponent() override;
	void LoadComponent(const nlohmann::json& compJson) override;
	nlohmann::json SaveComponent() override;
};

