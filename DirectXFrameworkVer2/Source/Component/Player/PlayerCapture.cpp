#include "PlayerCapture.h"
#include "Camera/CameraAnimation.h"
#include "Camera/FirstPersonCamera.h"
#include "GameObject.h"
#include "PlayerMover.h"

PlayerCapture::PlayerCapture(GameObject* owner)
	: Component(owner, 10)
{
}

void PlayerCapture::StartRuntime()
{
	mIsCaptured = false;
}

/**
 * @details
 * - すでに掴まれている場合は、演出を再開せずに終了する
 * - 移動と視点操作を停止する
 * - カメラのCameraAnimationが有効なら、ジャンプスケアを開始する
 */
void PlayerCapture::OnCaptured(GameObject& captor)
{
	if (mIsCaptured) return;

	mIsCaptured = true;
	if (auto* mover = mOwner->GetComponent<PlayerMover>())
	{
		mover->SetEnabled(false);
	}
	if (auto* camera = mOwner->GetComponentInChildren<FirstPersonCamera>())
	{
		camera->SetEnabled(false);
	}
	if (auto* animation = mOwner->GetComponentInChildren<CameraAnimation>(); animation && animation->IsEnabled())
	{
		animation->BeginCapture(captor);
	}
}
