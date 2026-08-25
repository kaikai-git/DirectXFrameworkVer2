#include "PlayerLightExposure.h"
#include "Player/PlayerColliderMarker.h"
#include "Collider.h"
#include "GameObject.h"
#include "Transform.h"
#include "Light/LightManager.h"

PlayerLightExposure::PlayerLightExposure(
	GameObject* owner,
	const int& updateOrder)
	: Component(owner, updateOrder)
{
	componentName = "PlayerLightExposure";
}

void PlayerLightExposure::Start()
{
	mPlayerColliderMarker = mOwner->GetComponent<PlayerColliderMarker>();
}

void PlayerLightExposure::Update(float deltaTime)
{
	mIllumination = 0.0f;

	if (!mPlayerColliderMarker)
	{
		return;
	}

	mPlayerColliderMarker->CollectCollider();
	const std::vector<Collider*>& markerColliders = mPlayerColliderMarker->GetMarkerColls();

	int validMarkerCount = 0;
	for (Collider* markerCollider : markerColliders)
	{
		if (!markerCollider ||
			!markerCollider->GetEnable() ||
			!markerCollider->GetOwner() ||
			!markerCollider->GetOwner()->GetActive())
		{
			continue;
		}

		Transform* markerTransform = markerCollider->GetOwner()->GetComponent<Transform>();
		if (!markerTransform)
		{
			continue;
		}

		mIllumination +=LightManager::GetInstance().CalculateIllumination(
				markerTransform->GetWorldPosition(),
				markerCollider->GetOwner());
		++validMarkerCount;
	}

	//個数で割って照度の平均を出す
	if (validMarkerCount > 0)
	{
		mIllumination /= static_cast<float>(validMarkerCount);
	}
}

void PlayerLightExposure::DebugComponent()
{
	ImGui::Text("Illumination: %.3f", mIllumination);
	ImGui::ProgressBar(
		mIllumination,
		ImVec2(-1.0f, 0.0f),
		"Illumination");
}

void PlayerLightExposure::LoadComponent(const nlohmann::json& compJson)
{
}

nlohmann::json PlayerLightExposure::SaveComponent()
{
	nlohmann::json compJson;
	compJson["Type"] = componentName;
	return compJson;
}
