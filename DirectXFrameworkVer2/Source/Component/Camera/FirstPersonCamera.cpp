#include "FirstPersonCamera.h"
#include "System/GameLoop/GameTime.h"
#include "Physics/MathUtility.h"
#include "SceneManager.h"
#include "InputAction.h"
#include "Transform.h"
#include "GameObject.h"
#include "CursorLock.h"
#include <algorithm>
#include <iostream>

/**
 * @brief 設定値をプロパティとして登録し、Inspector と JSON で定義を共有する
 * @param owner 所有するゲームオブジェクト
 * @param updateOrder 更新順序
 */
FirstPersonCamera::FirstPersonCamera(GameObject* owner, int updateOrder)
	: Component(owner, updateOrder)
{
	// 設定値の表示と永続化を同じ定義にまとめ、親クラスのPropertyにも追加する。
	RegisterFloatProperty("LookSpeed", "視点速度", mLookSpeed, 1.0f, 1.0f, 720.0f);
	RegisterFloatProperty("MouseLookSensitivity", "マウスの視点感度", mMouseLookSensitivity, 0.01f, 0.0f, 2.0f);
	RegisterFloatProperty("MinPitch", "ピッチ角の下限", mMinPitch, 0.1f, 0.0f, 0.0f, PropertyFlags::Serialize);
	RegisterFloatProperty("MaxPitch", "ピッチ角の上限", mMaxPitch, 0.1f, 0.0f, 0.0f, PropertyFlags::Serialize);
	RegisterBoolProperty("InvertY", "上下反転", mInvertY);
	RegisterFloatProperty("DeathDropDistance", "死亡時の落下距離", mDeathDropDistance, 0.1f, 0.0f, 20.0f);
	RegisterFloatProperty("DeathRollAngle", "死亡時のロール角", mDeathRollAngle, 1.0f, -180.0f, 180.0f);
	RegisterFloatProperty("DeathTransitionDuration", "死亡演出の時間 (秒)", mDeathTransitionDuration, 0.05f, 0.01f, 10.0f);

}

void FirstPersonCamera::StartRuntime()
{
	if (!mTransform) return;

	//名前が変わっても親子関係を復元できるよう、プレイヤーをTagで特定する。
	Scene* scene = SceneManager::GetInstance().GetCurrentScene();
	GameObject* player = scene ? scene->FindGameObjectWithTag(Tag::Player) : nullptr;
	if (!player)
	{
		std::cerr << "FirstPersonCamera: Player with Tag::PLAYER was not found." << std::endl;
	}
	if (player)
	{
		mPlayerTransform = player->GetComponent<Transform>();
		if (mPlayerTransform && mTransform->GetParent() != mPlayerTransform)
		{
			mTransform->SetParent(mPlayerTransform,false);
		}
	}

	// GUIなどですでに親子設定されている場合はこちらを優先する
	if (mTransform->GetParent())
	{
		mPlayerTransform = mTransform->GetParent();
	}

	SyncLookAnglesFromTransform();
}

void FirstPersonCamera::SyncLookAnglesFromTransform()
{
	if (!mTransform) return;

	//カメラの上下角度を取得
	const Vector3 cameraEuler = mTransform->QuaternionToEuler(mTransform->GetLocalRotation());
	// 保存値や演出の角度が上下限を超えていても、操作は許可された範囲内の角度から再開する。
	mPitch = std::clamp(cameraEuler.x, mMinPitch, mMaxPitch);

	//プレイヤーの左右角度を取得
	const Quaternion yawSource = mPlayerTransform ? mPlayerTransform->GetLocalRotation() : mTransform->GetLocalRotation();
	mYaw = mTransform->QuaternionToEuler(yawSource).y;
}

void FirstPersonCamera::UpdateRuntime()
{
	const float deltaTime = Time::GetDeltaTime();
	if (mIsDeathCameraPlaying)
	{
		UpdateDeathCamera(deltaTime);
		return;
	}
	if (mIsDead)
	{
		return;
	}
	CursorLock::RequestLock();

	if (!IsEnabled() || !mTransform)
	{
		return;
	}

	const DirectX::XMFLOAT2 lookInput = InputAction::GetVector2(Action::Look);
	const DirectX::XMFLOAT2 mouseLookInput = InputAction::GetVector2(Action::MouseLook);
	mYaw += lookInput.x * mLookSpeed * deltaTime + mouseLookInput.x * mMouseLookSensitivity;

	const float pitchDirection = mInvertY ? 1.0f : -1.0f;
	mPitch += (lookInput.y * mLookSpeed * deltaTime + mouseLookInput.y * mMouseLookSensitivity) * pitchDirection;
	mPitch = std::clamp(mPitch, mMinPitch, mMaxPitch);

	if (mPlayerTransform)
	{
		// 水平回転はプレイヤーへ適用し、移動方向と視線方向を一致させる
		mPlayerTransform->SetLocalRotation(0.0f, mYaw, 0.0f);

		// 上下回転は子カメラだけへ適用する
		// SetLocalRotationは傾き→上下→左右の順に回転するため、リーンの傾きは
		// 上下を向いた後の視線方向を軸にかかり、見上げ・見下ろし中も画面が素直に傾く。
		mTransform->SetLocalRotation(mPitch, 0.0f, mLeanRoll);
	}
	else
	{
		// 親がない場合も単体の一人称カメラとして動作させる
		mTransform->SetLocalRotation(mPitch, mYaw, mLeanRoll);
	}
}

/**
 * @brief 死亡した瞬間に呼ぶ
 *アニメーションのパラメータ設定
 */
void FirstPersonCamera::RequestDeathCamera()
{
	if (!mTransform || mIsDeathCameraPlaying || mIsDead) return;
	mDeathStartPosition = mTransform->GetLocalPosition();
	mDeathTargetPosition = mDeathStartPosition + DirectX::SimpleMath::Vector3(0.0f, -mDeathDropDistance, 0.0f);
	mDeathStartRotation = mTransform->QuaternionToEuler(mTransform->GetLocalRotation());
	mDeathTargetRotation = mDeathStartRotation;
	mDeathTargetRotation.z += mDeathRollAngle;
	mDeathElapsedTime = 0.0f;
	mIsDeathCameraPlaying = true;
}

void FirstPersonCamera::UpdateDeathCamera(float deltaTime)
{
	if (!mTransform) return;
	mDeathElapsedTime += deltaTime;
	const float progress = std::clamp(mDeathElapsedTime / (std::max)(mDeathTransitionDuration, MathUtility::ZeroEpsilon), 0.0f, 1.0f);
	const float smoothProgress = progress * progress * (3.0f - 2.0f * progress);
	mTransform->SetLocalPosition(DirectX::SimpleMath::Vector3::Lerp(mDeathStartPosition, mDeathTargetPosition, smoothProgress));
	mTransform->SetLocalRotation(DirectX::SimpleMath::Vector3::Lerp(mDeathStartRotation, mDeathTargetRotation, smoothProgress));
	if (progress >= 1.0f)
	{
		mIsDeathCameraPlaying = false;
		mIsDead = true;
	}
}

void FirstPersonCamera::DebugComponent()
{
	Component::DebugComponent();
	// 上下の限界角は互いに依存するため、現在値を使う編集制約を維持する。
	ImGui::DragFloat("ピッチ角の下限", &mMinPitch, 1.0f, -89.0f, mMaxPitch);
	ImGui::DragFloat("ピッチ角の上限", &mMaxPitch, 1.0f, mMinPitch, 89.0f);
}
