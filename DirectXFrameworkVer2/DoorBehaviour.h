#pragma once
#include "Component.h"
#include "IHoldInteracted.h"
#include "Transform.h"
#include "GameObjectReference.h"
/**
 * @brief ドアの開閉を行う。開き具合によって音の軋みを出してNPCを誘導
 */
class DoorBehaviour : public Component, public IHoldInteracted
{
	DECLARE_COMPONENT(DoorBehaviour)
public:
	DoorBehaviour(GameObject* owner, const int& updateOrder = 100);
	void Start()override;
	void Update(float deltaTime)override;

	void OnInteractStart(GameObject* interactor)override;
	void OnInteracting(GameObject* interactor)override;
	void OnInteractEnd(GameObject* interactor)override;

private:
	GameObjectReference mHingeObject;
	Transform* mTransform = nullptr;
	bool mIsInteracting = false;

	float currentOpenAngle = 0.0f;
	float mGrabStartOpenAngle = 0.0f;
	float mAngularVelocity = 0.0f;	//現在の角速度

	DirectX::SimpleMath::Vector3 mGrabStartDirection = DirectX::SimpleMath::Vector3::Zero;

	static constexpr float MAX_OPEN_ANGLE = 180.0f;

	Transform* mInteractorTransform = nullptr;
};

