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
	std::vector<Collider*>mChildCols;	//子オブジェクトのコライダー
public:
	const std::vector<Collider*>& GetMarkerColls() const { return mChildCols; }
	PlayerColliderMarker(GameObject* owner, const int& updateOrder = 1);
	void CollectCollider();	//このマーカーオブジェクトについているコライダー（マーカーの情報を取得)
	void StartRuntime()override;
};
