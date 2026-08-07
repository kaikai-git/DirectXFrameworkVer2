#include "PlayerColliderMarker.h"

PlayerColliderMarker::PlayerColliderMarker(GameObject* owner, const int& updateOrder)
	:Component(owner,updateOrder)
{
	componentName = "PlayerColliderMarker";

}

void PlayerColliderMarker::CollectCollider()
{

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
