#include "PlayerColliderMarker.h"
#include "Collider.h"
#include "GameObject.h"
#include <Transform.h>

PlayerColliderMarker::PlayerColliderMarker(GameObject* owner, const int& updateOrder)
	:Component(owner,updateOrder)
{

}


void PlayerColliderMarker::StartRuntime()
{
}

/**
 * @brief 自身の子オブジェクトについてるゲームオブジェクトとコライダーを回収
 *
 */
void PlayerColliderMarker::CollectCollider()
{
	mChildCols = mTransform->GetComponentsInChildren<Collider>();
}
