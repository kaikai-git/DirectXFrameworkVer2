#pragma once
#include "Component.h"
#include <SimpleMath.h>
#include "IInteracted.h"
#include "GameObjectReference.h"
class Transform;
class GameObjectReference;
class FirstPersonCamera;
class PlayerMover;
enum class LockerState
{
	CLOSED_OUTSIDE,		//プレイヤーが外にいて扉が閉じている
	OPENING_FOR_ENTRY,	//入るために扉を開いている
	MOVING_INSIDE,		//カメラをロッカー内へ移動している
	CLOSING_AFTER_ENTRY,//入った後に扉を閉じている
	CLOSED_INSIDE,		//プレイヤーが中にいて扉が閉じている
	OPENING_FOR_EXIT,	//出るために扉を開いている
	MOVING_OUTSIDE,		//カメラを元の位置へ戻している
	CLOSING_AFTER_EXIT	//出た後に扉を閉じている
};
/**
 * @brief ロッカーの開閉を行うクラス
 */
class LockerBehaviour : public Component ,public IInteracted
{
	DECLARE_COMPONENT(LockerBehaviour)

private:
	Transform* mTransform = nullptr;

	GameObjectReference mLockerCamTObj;								//ロッカー内のカメラのトランスフォーム用空オブジェクトの参照
	DirectX::SimpleMath::Vector3 mBaseRotationDegree;				//開閉処理で変更しないX・Zのローカル回転
	float mOpenLockerDegree = 135.0f;								//ロッカーが開いている時の角度
	float mCloseDegree = 0.0f;										//ロッカーが開じている時の角度
	float mOpenLockerDuration = 0.5f;								//ロッカーが開くのにかかる秒数
	float mCurrentDegree = 0.0f;									//ロッカーの現在の角度
	float mAngularSpeed = 0.0f;										//1秒あたりの回転速度
	float mTargetAngle = 0.0f;										//現在目指している開閉角度
	LockerState mLockerState = LockerState::CLOSED_OUTSIDE;		//現在のロッカーとプレイヤーの状態

	//プレイヤーカメラ関係
	GameObjectReference mFirstPersonCamObj;							//一人称カメラオブジェクトの参照
	Transform* mFirstPersonCamT = nullptr;							//一人称カメラオブジェクトのトランスフォーム 移中に視点入力を停止する
	FirstPersonCamera* mFirstPersonCamComp = nullptr;				//一人称カメラコンポーネント
	PlayerMover* mPlayerMover = nullptr;								//ロッカー内で停止するプレイヤー移動コンポーネント

	//ロッカーのカメラ関係のパラメータ
	Transform* mLockerCameraTransform = nullptr;					//ロッカーのカメラ位置
	DirectX::SimpleMath::Vector3 mCameraTransitionStartPosition;	//カメラが遷移する移動開始位置
	DirectX::SimpleMath::Quaternion mCameraTransitionStartRotation;	//カメラの遷移の開始回転
	DirectX::SimpleMath::Vector3 mCameraTransitionTargetPosition;	//カメラの遷移先の目標位置
	DirectX::SimpleMath::Quaternion mCameraTransitionTargetRotation;//カメラの遷移先の目標回転
	DirectX::SimpleMath::Vector3 mOutsideCameraPosition;			//ロッカーへ入る前のカメラ位置
	DirectX::SimpleMath::Quaternion mOutsideCameraRotation;		//ロッカーへ入る前のカメラ回転
	float mCameraTransitionDuration = 0.5f;							//カメラ移動にかける時間
	float mCameraTransitionElapsedTime = 0.0f;					//カメラ遷移の経過時間

	bool IsDoorTransitioning() const;
	bool IsCameraTransitioning() const;
	void BeginDoorTransition(float targetAngle, LockerState transitionState);
	void BeginCameraTransition(bool moveOutside);
	void CompleteDoorTransition();
	void CompleteCameraTransition();
	void SetPlayerControlEnabled(bool enabled);
	void UpdateTransitionCamera(float deltaTime);
public:
	LockerBehaviour(GameObject* owner, const int& updateOrder = 100);
	void Start() override;
	void Update(float deltaTime) override;
	void ApplyRotation(float deltaTime);
	void DebugComponent() override;
	void LoadComponent(const nlohmann::json& compJson) override;
	nlohmann::json SaveComponent() override;
	void OnInteracted()override;
	void SetLockerCameraObject(GameObject* gameObject) { mLockerCamTObj.Set(gameObject); }
	GameObject* GetLockerCameraObject() const { return mLockerCamTObj.Get(); }
	void RequestTransitionCamera();
	bool GetIsCameraTransitioning() const { return IsCameraTransitioning(); }
};
