#include "PlayerCapture.h"
#include "Camera/CameraAnimation.h"
#include "Camera/FirstPersonCamera.h"
#include "GameObject.h"
#include "PlayerMover.h"

PlayerCapture::PlayerCapture(GameObject* owner)
	: Component(owner, 10)
{
}

/**
 * @details
 * - 掴まれた状態を解除する
 * - プレイヤーから移動用のコンポーネントを、子から一人称カメラを取得する
 */
void PlayerCapture::StartRuntime()
{
	mIsCaptured = false;
	mPlayerMover = mOwner->GetComponent<PlayerMover>();
	mFirstPersonCamera = mOwner->GetComponentInChildren<FirstPersonCamera>();
	mCameraAnimation = mOwner->GetComponentInChildren<CameraAnimation>();


}

/**
 * @details
 * - すでに掴まれている場合は、演出を再開せずに終了する
 * - 移動と視点操作を停止する
 * - カメラのCameraAnimationが有効なら、ジャンプスケアを開始する
 */
void PlayerCapture::OnCaptured(GameObject& enemy)
{
	if (mIsCaptured) return;

	mIsCaptured = true;

	if (mPlayerMover)
	{
		mPlayerMover->SetEnabled(false);
	}
	if (mFirstPersonCamera)
	{
		mFirstPersonCamera->SetEnabled(false);
	}

	
	mCameraAnimation->BeginCapture(enemy);
	
}
