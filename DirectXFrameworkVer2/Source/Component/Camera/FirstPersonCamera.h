#pragma once
#include "Component.h"

class Transform;

/**
 * @brief 一人称視点の回転操作を扱うコンポーネント
 */
class FirstPersonCamera : public Component
{
	DECLARE_COMPONENT(FirstPersonCamera)

public:
	FirstPersonCamera(GameObject* owner, const int& updateOrder = 0);

	void Start() override;
	void Update(float deltaTime) override;
	void DebugComponent() override;
	nlohmann::json SaveComponent() override;
	void LoadComponent(const nlohmann::json& compJson) override;
	float GetLookSpeed()const { return lookSpeed; }
	void RequestDeathCamera();
private:
	Transform* transform = nullptr;
	Transform* playerTransform = nullptr;
	float yaw = 0.0f;
	float pitch = 0.0f;
	float lookSpeed = 120.0f;
	float mouseLookSensitivity = 0.15f;	//マウスが1ピクセル動いたときの回転角度
	float minPitch = -89.0f;
	float maxPitch = 89.0f;
	bool invertY = false;

	//死亡時のカメラモーション設定
	DirectX::SimpleMath::Vector3 mDeathStartPosition;	//死亡時のカメラ座標
	DirectX::SimpleMath::Vector3 mDeathTargetPosition;
	DirectX::SimpleMath::Vector3 mDeathStartRotation;	//死亡時のカメラ回転
	DirectX::SimpleMath::Vector3 mDeathTargetRotation;
	float mDeathDropDistance = 3.0f;					//落下する高さ
	float mDeathRollAngle = 90.0f;
	float mDeathTransitionDuration = 0.8f;
	float mDeathElapsedTime = 0.0f;
	bool mIsDeathCameraPlaying = false;					//死亡カメラモーション中か
	bool mIsDead = false;
	void UpdateDeathCamera(float deltaTime);
};
