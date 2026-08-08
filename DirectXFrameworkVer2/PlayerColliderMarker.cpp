#include "PlayerColliderMarker.h"
#include "Collider.h"
#include "GameObject.h"
#include <Transform.h>

PlayerColliderMarker::PlayerColliderMarker(GameObject* owner, const int& updateOrder)
	:Component(owner,updateOrder)
{
	componentName = "PlayerColliderMarker";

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



void PlayerColliderMarker::DebugComponent()
{
}

void PlayerColliderMarker::LoadComponent(const nlohmann::json& compJson)
{
}

nlohmann::json PlayerColliderMarker::SaveComponent()
{
	nlohmann::json compJson;
	compJson["Type"] = componentName;

	return compJson;
}
