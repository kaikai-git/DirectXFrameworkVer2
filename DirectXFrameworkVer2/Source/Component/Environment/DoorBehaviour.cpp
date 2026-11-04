#include "DoorBehaviour.h"
#include "GameObject.h"
#include "SoundManager.h"
#include "SoundEventSystem.h"
#include <array>
#include <cmath>
#include <algorithm>

namespace
{
	const float MinDoorstopAngularVelocity = 0.0001f;	//音を止める角速度
}
DoorBehaviour::DoorBehaviour(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
	RegisterGameObjectProperty("HingeObject", "HingeObject", mHingeObject);
	RegisterFloatProperty("AngularDamping", "AngularDamping", mAngularDamping);
	// 施錠状態は封鎖するComponentが実行時に決めるため、確認専用としシーンには保存しない。
	RegisterBoolProperty("IsLocked", "Locked", mIsLocked, PropertyFlags::Debug | PropertyFlags::ReadOnly);
}

void DoorBehaviour::SetLocked(bool isLocked)
{
	mIsLocked = isLocked;
	if (mIsLocked)
	{
		// 掴んでいる途中で施錠された場合も、手を離すまで回り続けないよう操作と惰性を打ち切る。
		mIsInteracting = false;
		mInteractorTransform = nullptr;
		mAngularVelocity = 0.0f;
	}
}

void DoorBehaviour::UpdateRuntime(float deltaTime)
{
	if (mIsInteracting)
	{
		//ドアを離した後の惰性の回転を計算
		const float angleDelta = mCurrentOpenAngle - mPreviousOpenAngle;
		mAngularVelocity = angleDelta / deltaTime;		//角速度を更新

		mPreviousOpenAngle = mCurrentOpenAngle;
		UpdateCreakSound(std::fabs(angleDelta) > MinDoorstopAngularVelocity);
		return;
	}

	// 十分遅くなったら停止
	if (std::fabs(mAngularVelocity) <= MinDoorstopAngularVelocity)
	{
		mAngularVelocity = 0.0f;
		UpdateCreakSound(false);
		return;
	}

	const float previousAngle = mCurrentOpenAngle;
	//残っている角速度でドアを回転
	mCurrentOpenAngle += mAngularVelocity * deltaTime;

	// 摩擦によって徐々に減速　
	if (mAngularVelocity > 0.0f)
	{
		mAngularVelocity -= mAngularDamping * deltaTime;

		//減速しきったら停止
		if (mAngularVelocity < 0.0f)
		{
			mAngularVelocity = 0.0f;
		}
	}
	else
	{
		mAngularVelocity += mAngularDamping * deltaTime;

		//減速しきったら停止
		if (mAngularVelocity > 0.0f)
		{
			mAngularVelocity = 0.0f;
		}
	}

	//開閉範囲を制限
	const float clampedAngle = std::clamp(mCurrentOpenAngle, 0.0f, MaxOpenAngle);

	if (clampedAngle != mCurrentOpenAngle)
	{
		//ドアが端に到達したので慣性を止める
		mAngularVelocity = 0.0f;
	}

	mCurrentOpenAngle = clampedAngle;

	// 実際のTransformへ反映
	mTransform->SetWorldRotation(0.0f,mCurrentOpenAngle,0.0f);
	UpdateCreakSound(std::fabs(mCurrentOpenAngle - previousAngle) > MinDoorstopAngularVelocity);
}

void DoorBehaviour::UpdateCreakSound(bool isRotating)
{
	//停止か限りなく回転していないとき
	if (!isRotating)
	{
		//音を止めて初期化
		SoundManager::GetInstance().StopSE(mCurrentCreakLabel, mOwner);
		mCurrentCreakLabel = SELabel::Max;
		mNextCreakIndex = 0;
		return;
	}

	//SEが再生中の時は更新しない
	if (mCurrentCreakLabel != SELabel::Max
		&& SoundManager::GetInstance().IsSEPlaying(mCurrentCreakLabel, mOwner))
	{
		return;
	}

	const SELabel nextLabel = CreakLabels[mNextCreakIndex];
	mNextCreakIndex = (mNextCreakIndex + 1) % static_cast<int>(CreakLabels.size());
	mCurrentCreakLabel = nextLabel;


	//ドアのサウンド発生依頼
	SoundEmitRequest doorCreaking{};
	doorCreaking.position = mTransform->GetWorldPosition();
	doorCreaking.seLabel = nextLabel;
	doorCreaking.source = mOwner;
	SoundEventSystem::GetInstance().Emit(doorCreaking);
}


void DoorBehaviour::OnInteractStart(GameObject* interactor)
{
	if (mIsLocked)
	{
		return;
	}

	mInteractorTransform = interactor->GetComponent<Transform>();

	Vector3 hingePosition = mHingeObject.Get()->GetComponent<Transform>()->GetWorldPosition();

	Vector3 direction = mInteractorTransform->GetWorldPosition() - hingePosition;

	// 高さ方向は無視
	direction.y = 0.0f;
	// 単位ベクトルにそろえ、後続の外積から角度差だけを取り出す。
	direction.Normalize();

	// 掴んだ瞬間の情報を保存
	mGrabStartDirection = direction;
	mGrabStartOpenAngle = mCurrentOpenAngle;
	mPreviousOpenAngle = mCurrentOpenAngle;
	mAngularVelocity = 0.0f;

	mIsInteracting = true;
}


void DoorBehaviour::OnInteracting(GameObject* interactor)
{
	// 長押しのまま板が外れた場合など、OnInteractStartを経ずに呼ばれると掴んだ基準が無いため、
	// 押し直して掴むまでは動かさない。
	if (mIsLocked || !mIsInteracting)
	{
		return;
	}

	Vector3 hingePosition = mHingeObject.Get()->GetComponent<Transform>()->GetWorldPosition();

	mCurrentOpenAngle = std::clamp(mCurrentOpenAngle, 0.0f, MaxOpenAngle);

	Vector3 currentDirection = mInteractorTransform->GetWorldPosition() - hingePosition;

	currentDirection.y = 0.0f;
	// 距離による影響を除き、両ベクトル間の角度をDot/Crossから求められるようにする。
	currentDirection.Normalize();

	// Dotは角度の余弦、CrossのY成分はXZ平面での回転方向を表すため、atan2で符号付き角度を復元する。
	const float dot = std::clamp(mGrabStartDirection.Dot(currentDirection),-1.0f,1.0f);

	Vector3 cross = mGrabStartDirection.Cross(currentDirection);

	const float deltaAngle = DirectX::XMConvertToDegrees(std::atan2(cross.y, dot));

	mCurrentOpenAngle = mGrabStartOpenAngle + deltaAngle;

	mCurrentOpenAngle = std::clamp(mCurrentOpenAngle,0.0f,MaxOpenAngle);

	mTransform->SetWorldRotation(0.0f,mCurrentOpenAngle,0.0f);
}

void DoorBehaviour::OnInteractEnd(GameObject* interactor)
{
	mIsInteracting = false;
	mInteractorTransform = nullptr;
}
