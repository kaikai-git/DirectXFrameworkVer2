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

	void StartRuntime() override;
	void UpdateRuntime(float deltaTime) override;
	void DebugComponent() override;
	float GetLookSpeed()const { return mLookSpeed; }
	void RequestDeathCamera();
	/**
	 * @brief 現在のカメラとプレイヤーの回転から、視点操作の基準になる上下・左右角を取り直す
	 *
	 * 演出などで外部からTransformを動かした後に操作を戻す場合に呼ぶ。
	 * 呼ばずに有効化すると、次の更新で演出前の角度へ視点が戻ってしまう。
	 */
	void SyncLookAnglesFromTransform();
private:
	Transform* mPlayerTransform = nullptr;
	float mYaw = 0.0f;
	float mPitch = 0.0f;
	float mLookSpeed = 120.0f;
	float mMouseLookSensitivity = 0.15f;	//マウスが1ピクセル動いたときの回転角度
	float mMinPitch = -89.0f;
	float mMaxPitch = 89.0f;
	bool mInvertY = false;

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
