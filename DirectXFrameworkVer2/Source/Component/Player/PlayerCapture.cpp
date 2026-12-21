#include "PlayerCapture.h"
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
}

/**
 * @details
 * - すでに掴まれている場合は終了する
 * - 掴まれた状態を記録し、移動と視点操作のコンポーネントがあればそれぞれ無効にする
 */
void PlayerCapture::OnCaptured(GameObject&)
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
}
