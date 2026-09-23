#include "PlayerColliderMarker.h"
#include "Collider.h"
#include "GameObject.h"
#include <Transform.h>

PlayerColliderMarker::PlayerColliderMarker(GameObject* owner, const int& updateOrder)
	:Component(owner,updateOrder)
{

}


void PlayerColliderMarker::Start()
{
}

/**
 * @brief 自身の子オブジェクトについてるゲームオブジェクトとコライダーを回収
 *
 */
void PlayerColliderMarker::CollectCollider()
{
	Transform* thisT = mOwner->GetComponent<Transform>();

	childCols = thisT->GetComponentsInChildren<Collider>();
}
