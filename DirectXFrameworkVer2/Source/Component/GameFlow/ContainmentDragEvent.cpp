#include "ContainmentDragEvent.h"
#include "BoxCollider.h"
#include "CapsuleCollider.h"
#include "Component/Animation/LimbIK.h"
#include "FirstPersonCamera.h"
#include "Physics/CollisionMath.h"
#include "Player/PlayerDetector.h"
#include "Player/PlayerInventory.h"
#include "Player/PlayerMover.h"
#include "System/GameLoop/GameTime.h"
#include "SoundManager.h"
#include "Transform.h"
#include "UI/ItemPickupMarker.h"
#include <algorithm>
#include <cmath>

using DirectX::SimpleMath::Quaternion;
using DirectX::SimpleMath::Vector3;

ContainmentDragEvent::ContainmentDragEvent(GameObject* owner)
	: Component(owner)
{
	RegisterGameObjectProperty("Player", "プレイヤー", mPlayer);
	RegisterGameObjectProperty("Camera", "一人称カメラ", mCamera);
	RegisterGameObjectProperty("Enemy", "通常の敵", mEnemy);
	RegisterGameObjectProperty("Warden", "演出用の敵", mWarden);
	RegisterGameObjectProperty("Woman", "引きずられる女性", mWoman);
	RegisterGameObjectProperty("HuddledWoman", "監禁部屋で震える女性", mHuddledWoman);
	RegisterGameObjectProperty("SinkBody", "シンクに横たわる女性", mSinkBody);
	RegisterGameObjectProperty("Door", "監禁部屋の扉", mDoor);
	RegisterGameObjectProperty("Bolts", "扉のかんぬき", mBolts);
	RegisterVector3Property("Focus", "注視点（ワールド）", mFocus);
	RegisterVector3Property("Travel", "人物の移動量（ワールド）", mTravel);
	RegisterVector3Property("DoorSlide", "扉の移動量（ローカル）", mDoorSlide);
	RegisterFloatProperty("Duration", "演出時間（秒）", mDuration, 0.05f, 1.0f, 30.0f);
}

/**
 * @details
 * - プレイヤーのカプセルが範囲に重なり、他の演出が操作を制限していないことを確認する
 * - 視線と操作状態、扉と人物の位置を保存して通常の敵を休止する
 * - 監禁部屋で震える女性を破棄し、演出用の2人の表示と同時に悲鳴を再生する
 */
bool ContainmentDragEvent::TryBegin()
{
	GameObject* player = mPlayer.Get();
	BoxCollider* box = mOwner->GetComponent<BoxCollider>();
	if (!player || !player->IsActive() || !box) return false;
	CapsuleCollider* capsule = player->GetComponent<CapsuleCollider>();
	Vector3 normal, contact;
	// 廊下を塞がないよう物理問い合わせから外したBoxColliderの形状だけを進入判定に使う。
	if (!capsule || !capsule->IsEnabled() || !CollisionMath::CapsuleOverlapsBox(
		capsule->GetWorldCapsule(), box->GetWorldBox(mOwner->GetTransform()->GetWorldMatrix()), normal, contact))
	{
		return false;
	}

	if (!mCamera.Get() || !mEnemy.Get() || !mWarden.Get() || !mWoman.Get() || !mDoor.Get() || !mBolts.Get()) return false;
	PlayerMover* mover = player->GetComponent<PlayerMover>();
	FirstPersonCamera* camera = mCamera.Get()->GetComponent<FirstPersonCamera>();
	if (!mover || !camera || !mover->IsEnabled() || !camera->IsEnabled()) return false;

	mPlayerRotation = player->GetTransform()->GetLocalRotation();
	mCameraRotation = mCamera.Get()->GetTransform()->GetLocalRotation();
	mWardenStart = mWarden.Get()->GetTransform()->GetWorldPosition();
	mWomanStart = mWoman.Get()->GetTransform()->GetWorldPosition();
	mClosedDoor = mDoor.Get()->GetTransform()->GetLocalPosition();
	mClosedBolts = mBolts.Get()->GetTransform()->GetLocalPosition();
	mover->SetEnabled(false);
	camera->SetEnabled(false);
	if (PlayerDetector* detector = player->GetComponent<PlayerDetector>())
	{
		mDetectorWasEnabled = detector->IsEnabled();
		detector->SetEnabled(false);
	}
	if (PlayerInventory* inventory = player->GetComponent<PlayerInventory>())
	{
		mInventoryWasEnabled = inventory->IsEnabled();
		inventory->SetEnabled(false);
	}
	if (ItemPickupMarker* marker = player->GetComponent<ItemPickupMarker>())
	{
		mMarkerWasEnabled = marker->IsEnabled();
		marker->SetEnabled(false);
	}
	mEnemyWasActive = mEnemy.Get()->IsActive();
	if (mEnemyWasActive) mEnemy.Get()->SetActive(false);
	// 操作を制限できた時点で切り替え、演出を開始できない間は部屋の女性を残す。
	if (GameObject* huddled = mHuddledWoman.Get(); huddled && huddled != mWoman.Get())
	{
		huddled->SetActive(false);
		huddled->Destroy();
	}
	mWarden.Get()->SetActive(true);
	mWoman.Get()->SetActive(true);
	SoundManager::GetInstance().PlaySE(SELabel::WomanShut, 1.0f, mOwner);
	return true;
}

/**
 * @details
 * - 2人の間隔を維持して移動し、敵の左手を女性の右足首に合わせる
 * - 2人が通過する前後に扉とかんぬきを同時に動かす
 * - 注視点への水平角と仰角を分けて補間し、終了まで注視を続ける
 */
void ContainmentDragEvent::ApplyPose(float progress)
{
	GameObject* warden = mWarden.Get();
	// 毎フレームの移動量を積算すると足首と手の位置がずれるため、開始位置を基準にする。
	const Vector3 offset = mTravel * progress;
	warden->GetTransform()->SetWorldPosition(mWardenStart + offset);
	mWoman.Get()->GetTransform()->SetWorldPosition(mWomanStart + offset);
	if (LimbIK* arm = LimbIK::Find(*warden, LimbRole::LeftArm))
	{
		LimbIKRequest grip;
		grip.priority = LimbIKPriority::Staging;
		grip.anchor = mWarden;
		// 敵の左腰の下に手首を下ろす。女性の右脚はDragAnkleIKで補正後の手の位置に合わせる。
		grip.localPosition = Vector3(-33.0f, 76.0f, -6.0f);
		grip.requester = this;
		arm->Request(grip);
	}

	// 扉とカメラが動き始めと終わりで急停止しないよう、両端で速度が0になる曲線を使う。
	const auto smooth = [](float value)
	{
		const float t = std::clamp(value, 0.0f, 1.0f);
		return t * t * (3.0f - 2.0f * t);
	};
	// 敵が扉に着く前に開け、最後尾の女性の頭が扉を抜けてから閉じる。
	const float open = smooth(progress / 0.10f) - smooth((progress - 0.53f) / 0.14f);
	mDoor.Get()->GetTransform()->SetLocalPosition(mClosedDoor + mDoorSlide * open);
	mBolts.Get()->GetTransform()->SetLocalPosition(mClosedBolts + mDoorSlide * open);

	Transform* player = mPlayer.Get()->GetTransform();
	Transform* camera = mCamera.Get()->GetTransform();
	const Vector3 direction = mFocus - camera->GetWorldPosition();
	// 一人称カメラと同様に左右は親、上下は子で回す。上を見るときのピッチは負になる。
	const float yaw = std::atan2(direction.x, direction.z);
	const float pitch = -std::atan2(direction.y, std::hypot(direction.x, direction.z));
	const float weight = smooth(progress / 0.12f);
	player->SetLocalRotation(Quaternion::Slerp(mPlayerRotation, Quaternion::CreateFromAxisAngle(Vector3::UnitY, yaw), weight));
	camera->SetLocalRotation(Quaternion::Slerp(mCameraRotation, Quaternion::CreateFromAxisAngle(Vector3::UnitX, pitch), weight));
}

/**
 * @details
 * - 演出用の人物を隠し、扉と通常の敵を元に戻す
 * - 操作再開時に視線が跳ねないよう、一人称カメラの内部角度を終了時の視線に同期する
 * - 再進入しても演出を開始しないよう完了を記録する
 */
void ContainmentDragEvent::Finish()
{
	if (GameObject* actor = mWarden.Get()) actor->SetActive(false);
	if (GameObject* actor = mWoman.Get()) actor->SetActive(false);
	if (GameObject* door = mDoor.Get()) door->GetTransform()->SetLocalPosition(mClosedDoor);
	if (GameObject* bolts = mBolts.Get()) bolts->GetTransform()->SetLocalPosition(mClosedBolts);
	if (GameObject* enemy = mEnemy.Get(); enemy && mEnemyWasActive) enemy->SetActive(true);
	if (GameObject* player = mPlayer.Get())
	{
		if (PlayerMover* mover = player->GetComponent<PlayerMover>()) mover->SetEnabled(true);
		if (PlayerDetector* detector = player->GetComponent<PlayerDetector>()) detector->SetEnabled(mDetectorWasEnabled);
		if (PlayerInventory* inventory = player->GetComponent<PlayerInventory>()) inventory->SetEnabled(mInventoryWasEnabled);
		if (ItemPickupMarker* marker = player->GetComponent<ItemPickupMarker>()) marker->SetEnabled(mMarkerWasEnabled);
	}
	if (GameObject* camera = mCamera.Get())
	{
		if (FirstPersonCamera* look = camera->GetComponent<FirstPersonCamera>())
		{
			look->SyncLookAnglesFromTransform();
			look->SetEnabled(true);
		}
	}
	mPlaying = false;
	mFinished = true;
}

/**
 * @details
 * - 未再生なら進入したフレームから演出を開始する
 * - 参照先が失われた場合も操作を戻し、残っている人物を片付ける
 * - ゲーム内時間で演出を進め、最後まで再生できた場合だけシンクの女性を表示する
 */
void ContainmentDragEvent::UpdateRuntime()
{
	if (mFinished) return;
	if (!mPlaying)
	{
		mPlaying = TryBegin();
		if (!mPlaying) return;
	}
	if (!mPlayer.Get() || !mCamera.Get() || !mWarden.Get() || !mWoman.Get() || !mDoor.Get() || !mBolts.Get())
	{
		Finish();
		return;
	}
	mElapsed += Time::GetDeltaTime();
	const float progress = std::clamp(mElapsed / (std::max)(mDuration, 0.01f), 0.0f, 1.0f);
	ApplyPose(progress);
	if (progress >= 1.0f)
	{
		Finish();
		if (GameObject* body = mSinkBody.Get()) body->SetActive(true);
	}
}
