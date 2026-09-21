#pragma once

#include "Component.h"

class PlayerColliderMarker;

/**
 * @brief PlayerMarkerを使用してプレイヤー全体の照度を計測する
 */
class PlayerLightExposure : public Component
{
	DECLARE_COMPONENT(PlayerLightExposure)

private:
	PlayerColliderMarker* mPlayerColliderMarker = nullptr;
	float mIllumination = 0.0f; //全PlayerMarkerの平均照度（0.0～1.0）

public:
	PlayerLightExposure(GameObject* owner, const int& updateOrder = 2);

	void Start() override;
	void Update(float deltaTime) override;
	void DebugComponent() override;
	void LoadComponent(const nlohmann::json& compJson) override;
	nlohmann::json SaveComponent() override;

	float GetIllumination() const { return mIllumination; }
};
