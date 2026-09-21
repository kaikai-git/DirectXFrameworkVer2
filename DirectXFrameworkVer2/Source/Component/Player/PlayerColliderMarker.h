#pragma once
#include "Component.h"

class Collider;
/**
 * @brief 敵の視線判定に使用するマーカーコライダーを扱う
 */
class PlayerColliderMarker : public Component
{
	DECLARE_COMPONENT(PlayerColliderMarker)

private:
	std::vector<Collider*>childCols;	//子オブジェクトのコライダー
public:
	const std::vector<Collider*>& GetMarkerColls() const { return childCols; }
	PlayerColliderMarker(GameObject* owner, const int& updateOrder = 1);
	void CollectCollider();	//このマーカーオブジェクトについているコライダー（マーカーの情報を取得)
	void Start()override;
	void DebugComponent() override;
	void LoadComponent(const nlohmann::json& compJson) override;
	nlohmann::json SaveComponent() override;
};

