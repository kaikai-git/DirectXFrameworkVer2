#pragma once
#include "Component.h"
#include "IHoldInteracted.h"
#include "Transform.h"
#include "GameObjectReference.h"
#include "SoundTypes.h"
/**
 * @brief ドアの開閉を行う。開き具合によって音の軋みを出してNPCを誘導
 */
class DoorBehaviour : public Component, public IHoldInteracted
{
	DECLARE_COMPONENT(DoorBehaviour)
public:
	DoorBehaviour(GameObject* owner, const int& updateOrder = 100);
	void Start()override;
	/**
	 * @brief ドアの慣性回転を更新し、実際の回転に合わせて軋み音を切り替える
	 * @param deltaTime 前回の更新からの経過時間
	 */
	void Update(float deltaTime)override;

	void OnInteractStart(GameObject* interactor)override;
	void OnInteracting(GameObject* interactor)override;
	void OnInteractEnd(GameObject* interactor)override;

private:

	static constexpr std::array<SE_LABEL, 3> creakLabels =
	{
		SE_LABEL::DOOR_CRACK,
		SE_LABEL::DOOR_CRACK_B,
		SE_LABEL::DOOR_CRACK_C
	};
	GameObjectReference mHingeObject;
	Transform* mTransform = nullptr;
	bool mIsInteracting = false;

	float currentOpenAngle = 0.0f;
	float mGrabStartOpenAngle = 0.0f;
	float mAngularVelocity = 0.0f;		//現在の角速度
	float mPreviousOpenAngle = 0.0f;	//現在の角速度
	float mAngularDamping = 90.0f;		//角速度の減衰量[degree/sec^2]

	DirectX::SimpleMath::Vector3 mGrabStartDirection = DirectX::SimpleMath::Vector3::Zero;

	static constexpr float MAX_OPEN_ANGLE = 180.0f;

	Transform* mInteractorTransform = nullptr;
	SE_LABEL mCurrentCreakLabel = SE_LABEL::MAX;
	int mNextCreakIndex = 0;

	/**
	 * @brief ドアの回転中に軋み音を再生し、回転停止時にこのドアの音だけを止める
	 * @param isRotating 今回の更新でドアが実際に回転したか
	 */
	void UpdateCreakSound(bool isRotating);
};

