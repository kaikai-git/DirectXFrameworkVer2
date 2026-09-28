#include "PlayerLightExposure.h"
#include "Player/PlayerColliderMarker.h"
#include "Collider.h"
#include "GameObject.h"
#include "Transform.h"
#include "Light/LightManager.h"

/**
 * @brief 設定値と確認専用値を登録し、InspectorとJSONで定義を共有する
 * @param owner 所有するゲームオブジェクト
 * @param updateOrder 更新順序
 */
PlayerLightExposure::PlayerLightExposure(
	GameObject* owner,
	const int& updateOrder)
	: Component(owner, updateOrder)
{
	// 設定値の表示と永続化を同じ定義にまとめ、親クラスのPropertyにも追加する。
	RegisterFloatProperty("Illumination", "Illumination", mIllumination, 0.1f, 0.0f, 0.0f, PropertyFlags::Debug | PropertyFlags::ReadOnly);

}

void PlayerLightExposure::StartRuntime()
{
	mPlayerColliderMarker = mOwner->GetComponent<PlayerColliderMarker>();
}

void PlayerLightExposure::UpdateRuntime(float deltaTime)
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
	Component::DebugComponent();
	ImGui::ProgressBar(mIllumination, ImVec2(-1.0f, 0.0f), "Illumination");
}
