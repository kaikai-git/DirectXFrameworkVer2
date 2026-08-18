#pragma once
#include "Component.h"
#include <SimpleMath.h>

class Transform;

 enum class LockerState
{
	CLOSE,
	TRANSITION,
	OPEN
};
/**
 * @brief ロッカーの開閉を行うクラス
 */
class LockerBehaviour : public Component
{
	private:
		Transform* mTransform = nullptr;              
		float mOpenLockerDegree = 135.0f;	//ロッカーが開いている時の角度
		float mOpenLockerDuration = 0.5f;	//ロッカーが開くのにかかる秒数
		float mCurrentDegree = 0.0f;	//ロッカーの現在の角度
		float mAngularSpeed = 0.0f;			//1秒あたりの回転速度
		float targetAngle = 0.0f;
		LockerState currentLockerState = LockerState::CLOSE;

	public:
		LockerBehaviour(GameObject* owner, const int& updateOrder = 100);
		void Start() override;
		void Update(float deltaTime) override;
		void ApplyRotation(float deltaTime);
		void DebugComponent() override;
		void LoadComponent(const nlohmann::json& compJson) override;
		nlohmann::json SaveComponent() override;
		void OnInteracted();
};
