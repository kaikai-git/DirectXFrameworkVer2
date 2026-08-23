#pragma once
#include "Component.h"
#include <SimpleMath.h>
#include "IInteracted.h"
#include "GameObjectReference.h"
class Transform;
class GameObjectReference;
enum class LockerState
{
	CLOSE,
	TRANSITION,
	OPEN
};
/**
 * @brief ロッカーの開閉を行うクラス
 */
class LockerBehaviour : public Component ,public IInteracted
{
private:
	Transform* mTransform = nullptr;

	GameObjectReference mLockerCamTObj;				//ロッカー内のカメラのトランスフォーム
	DirectX::SimpleMath::Vector3 mBaseRotationDegree; //開閉処理で変更しないX・Zのローカル回転
	float mOpenLockerDegree = 135.0f;	//ロッカーが開いている時の角度
	float mCloseDegree = 0.0f;		//ロッカーが開じている時の角度
	float mOpenLockerDuration = 0.5f;	//ロッカーが開くのにかかる秒数
	float mCurrentDegree = 0.0f;	//ロッカーの現在の角度
	float mAngularSpeed = 0.0f;			//1秒あたりの回転速度
	float mTargetAngle = 0.0f;			//現在目指している開閉角度
	bool mStartOpen = false;				//ゲーム開始時に開いているか
	LockerState currentLockerState = LockerState::CLOSE;

public:
	LockerBehaviour(GameObject* owner, const int& updateOrder = 100);
	void Start() override;
	void Update(float deltaTime) override;
	void ApplyRotation(float deltaTime);
	void DebugComponent() override;
	void LoadComponent(const nlohmann::json& compJson) override;
	nlohmann::json SaveComponent() override;
	void OnInteracted()override;

	//コードからロッカー内カメラの参照先を設定する
	void SetLockerCameraObject(GameObject* gameObject);
	GameObject* GetLockerCameraObject() const;
};
