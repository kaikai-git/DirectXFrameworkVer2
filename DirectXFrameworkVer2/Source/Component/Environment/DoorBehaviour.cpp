#include "DoorBehaviour.h"
#include "GameObject.h"
#include "SoundManager.h"
#include "SoundEventSystem.h"
#include "SoundLabelUtility.h"
#include "SoundLabelGUI.h"
#include "Physics/MathUtility.h"
#include <cmath>
#include <algorithm>

namespace
{
	const float MinDoorstopAngularVelocity = 0.0001f;	//音を止める角速度
}
DoorBehaviour::DoorBehaviour(GameObject* owner, int updateOrder)
	: Component(owner, updateOrder)
{
	RegisterGameObjectProperty("HingeObject", "HingeObject", mHingeObject);
	// 軋み音の候補はSEの名前の配列で保存する。番号で保存すると、SEの並びが変わったときに別の音が鳴ってしまうため。
	RegisterCustomProperty(
		PropertyFlags::Default,
		[this]
		{
			SoundLabelGUI::DrawList("Creak Sounds", mCreakSounds);
		},
		[this](const nlohmann::json& compJson)
		{
			SoundLabelUtility::LoadSoundLabels(compJson, "CreakSounds", mCreakSounds);
		},
		[this](nlohmann::json& compJson)
		{
			SoundLabelUtility::SaveSoundLabels(compJson, "CreakSounds", mCreakSounds);
		});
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
		return;
	}

	//SEが再生中の時は更新しない
	if (mCurrentCreakLabel != SELabel::Max
		&& SoundManager::GetInstance().IsSEPlaying(mCurrentCreakLabel, mOwner))
	{
		return;
	}

	// 候補をすべて外した場合は選べる音が無いため、軋み音を鳴らさない。
	if (mCreakSounds.empty())
	{
		return;
	}

	// 敵の足音と同じく、同じ素材が続いて機械的に聞こえないよう直前と違う音を選ぶ。
	const SELabel nextLabel = SoundLabelUtility::ChooseSoundLabel(mCreakSounds, mLastCreakLabel);
	mCurrentCreakLabel = nextLabel;
	mLastCreakLabel = nextLabel;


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

	// 高さ方向は無視し、単位ベクトルにそろえて、後続の外積から角度差だけを取り出せるようにする。
	// 蝶番の真上・真下にいると水平の向きが定まらず、開き角度の基準を作れないため掴ませない。
	Vector3 direction;
	if (!MathUtility::TryGetHorizontalDirection(mInteractorTransform->GetWorldPosition() - hingePosition, direction))
	{
		mInteractorTransform = nullptr;
		return;
	}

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

	// 距離による影響を除き、両ベクトル間の角度をDot/Crossから求められるよう水平な単位ベクトルにする。
	// 蝶番の真上・真下を通る瞬間は向きが定まらないため、このフレームは開き角度を変えない。
	Vector3 currentDirection;
	if (!MathUtility::TryGetHorizontalDirection(mInteractorTransform->GetWorldPosition() - hingePosition, currentDirection))
	{
		return;
	}

	// 掴んだ瞬間の向きから現在の向きまでの、上方向まわりの符号付き角度だけドアを回す。
	const float deltaAngle = DirectX::XMConvertToDegrees(
		MathUtility::CalculateYawAngle(mGrabStartDirection, currentDirection));

	mCurrentOpenAngle = mGrabStartOpenAngle + deltaAngle;

	mCurrentOpenAngle = std::clamp(mCurrentOpenAngle,0.0f,MaxOpenAngle);

	mTransform->SetWorldRotation(0.0f,mCurrentOpenAngle,0.0f);
}

void DoorBehaviour::OnInteractEnd(GameObject* interactor)
{
	mIsInteracting = false;
	mInteractorTransform = nullptr;
}
