#pragma once
#include "Component.h"

class Transform;

/**
 * @brief 一人称視点の回転操作を扱うコンポーネント
 */
class FirstPersonCamera : public Component
{
public:
	FirstPersonCamera(GameObject* owner, const int& updateOrder = 0);

	void Start() override;
	void Update(float deltaTime) override;
	void DebugComponent() override;
	nlohmann::json SaveComponent() override;
	void LoadComponent(const nlohmann::json& compJson) override;
	float GetLookSpeed()const { return lookSpeed; }
private:
	Transform* transform = nullptr;
	Transform* playerTransform = nullptr;
	float yaw = 0.0f;
	float pitch = 0.0f;
	float lookSpeed = 120.0f;
	float minPitch = -89.0f;
	float maxPitch = 89.0f;
	bool invertY = false;
};
