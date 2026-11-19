#include "EnemyDoorHandler.h"
#include "GameObject.h"
#include "Transform.h"
#include "NavMesh/NavMeshAgent.h"
#include "Enemy/EnemyMover.h"
#include "Enemy/EnemyAIController.h"
#include "Environment/DoorBehaviour.h"
#include "CapsuleCollider.h"
#include "Physics/ITouchReceiver.h"
#include "Physics/MathUtility.h"
#include <cmath>
#include <cstring>

using DirectX::SimpleMath::Vector3;
using DirectX::SimpleMath::Quaternion;

namespace
{
	/**
	 * @brief ドアの閉じた位置の箱から、板の面の法線（戸口を通り抜ける向き）を求める
	 * @param closedBox ドアの閉じた位置の箱
	 * @return 水平な単位ベクトル
	 */
	Vector3 CalculateDoorNormal(const DirectX::BoundingOrientedBox& closedBox)
	{
		// ドアはY軸まわりにしか回らないため、箱の向きで回した水平な2軸のうち、短い方が板の厚みの向き、つまり面の法線になる。
		const Quaternion orientation(closedBox.Orientation);
		Vector3 normal = Vector3::Transform(Vector3::UnitZ, orientation);
		if (closedBox.Extents.x < closedBox.Extents.z)
		{
			normal = Vector3::Transform(Vector3::UnitX, orientation);
		}
		normal.y = 0.0f;
		normal.Normalize();
		return normal;
	}

	/**
	 * @brief 符号を+1か-1で返す。0は+1として扱う
	 * @param value 調べる値
	 * @return 値の符号
	 */
	float SignOf(float value)
	{
		if (value < 0.0f)
		{
			return -1.0f;
		}
		return 1.0f;
	}
}

EnemyDoorHandler::EnemyDoorHandler(GameObject* owner, int updateOrder)
	: Component(owner, updateOrder)
{
	RegisterFloatProperty("DetectDistance", "Detect Distance", mDetectDistance, 0.5f, 0.0f, 200.0f);
	RegisterFloatProperty("PassableAngle", "Passable Angle", mPassableAngle, 1.0f, 0.0f, 90.0f);
	RegisterFloatProperty("ClosedAngle", "Closed Angle", mClosedAngle, 0.5f, 0.0f, 90.0f);
	RegisterFloatProperty("PushDelay", "Push Delay", mPushDelay, 0.05f, 0.0f, 5.0f);
	RegisterFloatProperty("RushPushDelay", "Rush Push Delay", mRushPushDelay, 0.05f, 0.0f, 5.0f);
	RegisterFloatProperty("PushDuration", "Push Duration", mPushDuration, 0.05f, 0.0f, 5.0f);
	RegisterFloatProperty("PushSpeed", "Push Speed", mPushSpeed, 0.5f, 0.0f, 200.0f);
	RegisterFloatProperty("RushPushSpeed", "Rush Push Speed", mRushPushSpeed, 0.5f, 0.0f, 200.0f);
	RegisterFloatProperty("OpenTimeout", "Open Timeout", mOpenTimeout, 0.1f, 0.0f, 20.0f);
	RegisterFloatProperty("CloseMargin", "Close Margin", mCloseMargin, 0.5f, 0.0f, 100.0f);
	RegisterFloatProperty("CloseTurnTime", "Close Turn Time", mCloseTurnTime, 0.05f, 0.0f, 5.0f);
	RegisterFloatProperty("CloseAngularSpeed", "Close Angular Speed", mCloseAngularSpeed, 1.0f, 1.0f, 720.0f);
	RegisterFloatProperty("CloseTimeout", "Close Timeout", mCloseTimeout, 0.1f, 0.0f, 20.0f);
}

void EnemyDoorHandler::StartRuntime()
{
	mNavMeshAgent = mOwner->GetComponent<NavMeshAgent>();
	mEnemyMover = mOwner->GetComponent<EnemyMover>();
	mEnemyAIController = mOwner->GetComponent<EnemyAIController>();
	mBodyCollider = mOwner->GetComponent<CapsuleCollider>();
	mDoorAction = DoorAction::None;
	mTargetDoor = nullptr;
	mDoorToClose = nullptr;

	// ドアはシーンに置かれたまま増減しないため、Play開始時に一度だけ集める。
	mDoors.clear();
	Scene* scene = SceneManager::GetInstance().GetCurrentScene();
	if (scene)
	{
		for (GameObject* object : scene->GetRawCurrentSceneGameObjects())
		{
			if (DoorBehaviour* door = object->GetComponent<DoorBehaviour>())
			{
				mDoors.push_back(door);
			}
		}
	}
}

void EnemyDoorHandler::UpdateRuntime(float deltaTime)
{
	if (!mNavMeshAgent || !mEnemyMover || !mEnemyAIController || !mTransform)
	{
		return;
	}
	mRepathCooldown = (std::max)(mRepathCooldown - deltaTime, 0.0f);

	switch (mDoorAction)
	{
	case DoorAction::None:
		// 閉める動作を先に調べ、閉め始めたフレームは次のドアを開けに行かない。
		TryStartClosing();
		if (mDoorAction == DoorAction::None)
		{
			TryStartOpening();
		}
		break;
	case DoorAction::Opening:
		UpdateOpening(deltaTime);
		break;
	case DoorAction::Closing:
		UpdateClosing(deltaTime);
		break;
	}
}

void EnemyDoorHandler::OnAnimationEvent(const AnimationEventInfo& info)
{
	if (mDoorAction == DoorAction::Opening && info.animationEvent.name == DoorPushEventName)
	{
		mIsPushRequested = true;
	}
}

void EnemyDoorHandler::TryStartOpening()
{
	// 攻撃中は立ち止まって鉈を振っているため、ドアを開けに行かない。
	const EnemyStateType state = mEnemyAIController->GetCurrentState();
	if (state == EnemyStateType::Attack || !mNavMeshAgent->HasPath())
	{
		return;
	}

	float doorDistance = 0.0f;
	DoorBehaviour* door = FindDoorOnPath(doorDistance);
	if (!door || doorDistance > mDetectDistance)
	{
		return;
	}

	// 経路を作った後に板で塞がれたドアは通れないため、通行止めになった戸口を避ける経路を探し直させる。
	if (door->IsLocked())
	{
		if (mRepathCooldown <= 0.0f && !mNavMeshAgent->GetPath().empty())
		{
			mEnemyMover->SetDestination(mNavMeshAgent->GetPath().back());
			mRepathCooldown = mRepathInterval;
		}
		return;
	}

	// 十分に開いているドアはそのまま通り抜ける。
	if (std::fabs(door->GetOpenAngle()) >= mPassableAngle)
	{
		return;
	}

	mTargetDoor = door;
	mDoorAction = DoorAction::Opening;
	mActionTime = 0.0f;
	mIsPushRequested = false;
	mHasStartedPush = false;
	mPushTime = 0.0f;
	// 追跡中はプレイヤーを追っているため、立ち止まる時間を短くして勢いよく開ける。
	mIsRushing = state == EnemyStateType::Chase;
	mStartSide = SignOf(CalculateSideDistance(*door, mTransform->GetWorldPosition()));

	// 閉じていたドアを巡回中に開けた場合だけ、通り抜けた後に閉め直す。もともと開いていたドアは元の状態に近いまま残す。
	mDoorToClose = nullptr;
	if (std::fabs(door->GetOpenAngle()) < mClosedAngle && state == EnemyStateType::Patrol)
	{
		mDoorToClose = door;
	}
	mNavMeshAgent->SetPaused(true);
}

void EnemyDoorHandler::UpdateOpening(float deltaTime)
{
	// 攻撃を始めた、または経路を捨てた場合は、ドアを開けるのをやめてステートの動作に任せる。
	const EnemyStateType state = mEnemyAIController->GetCurrentState();
	if (!mTargetDoor || state == EnemyStateType::Attack || !mNavMeshAgent->HasPath() || mTargetDoor->IsLocked())
	{
		mDoorToClose = nullptr;
		FinishAction();
		return;
	}

	mActionTime += deltaTime;
	FaceDoor(*mTargetDoor);

	// 手がドアに触れる瞬間はアニメーションのイベントで知らせる。イベントの無いクリップでも開けられるよう、一定時間で押し始める。
	float pushDelay = mPushDelay;
	if (mIsRushing)
	{
		pushDelay = mRushPushDelay;
	}
	if (!mHasStartedPush && (mIsPushRequested || mActionTime >= pushDelay))
	{
		mHasStartedPush = true;
		mPushTime = 0.0f;
	}

	// プレイヤーが体で押すのと同じ接触の通知で押す。ドアは押した側から遠ざかる向きに開くため、敵の体に板が当たらない。
	if (mHasStartedPush && mPushTime < mPushDuration)
	{
		TouchEvent touch{};
		touch.position = mTransform->GetWorldPosition();
		touch.pushSpeed = mPushSpeed;
		if (mIsRushing)
		{
			touch.pushSpeed = mRushPushSpeed;
		}
		touch.source = mOwner;
		ITouchReceiver::Send(mTargetDoor->GetOwner(), touch);
		mPushTime += deltaTime;
	}

	// 通れるまで開いたら歩き出す。開き切るのを待たないのは、残りはドアの惰性で開いていくため。
	if (std::fabs(mTargetDoor->GetOpenAngle()) >= mPassableAngle || mActionTime >= mOpenTimeout)
	{
		FinishAction();
	}
}

void EnemyDoorHandler::TryStartClosing()
{
	if (!mDoorToClose)
	{
		return;
	}

	// 調査や追跡に移った場合は急いでいるため閉めない。誰かが先に閉めた場合も閉める必要が無い。
	const EnemyStateType state = mEnemyAIController->GetCurrentState();
	if (state != EnemyStateType::Patrol || mDoorToClose->IsLocked() || std::fabs(mDoorToClose->GetOpenAngle()) < mClosedAngle)
	{
		mDoorToClose = nullptr;
		return;
	}

	// 戸口を通り抜けて、開け始めたときと反対側に出たかを、板の面に対する符号で判定する。
	const Vector3 position = mTransform->GetWorldPosition();
	const float side = CalculateSideDistance(*mDoorToClose, position);
	if (SignOf(side) == mStartSide)
	{
		return;
	}

	// 閉める板は蝶番を中心に、板の幅を半径として回る。その円の中にいると板が体に当たって閉まらないため、外へ出るまで待つ。
	DirectX::BoundingOrientedBox closedBox;
	if (!mDoorToClose->TryGetClosedWorldBox(closedBox))
	{
		mDoorToClose = nullptr;
		return;
	}
	const float doorWidth = 2.0f * (std::max)(closedBox.Extents.x, closedBox.Extents.z);
	Vector3 fromHinge = position - mDoorToClose->GetHingePosition();
	fromHinge.y = 0.0f;
	// 体は中心から半径の分だけ広がっているため、板の届く距離に体の半径を足した距離まで離れる必要がある。
	float bodyRadius = 0.0f;
	if (mBodyCollider)
	{
		bodyRadius = mBodyCollider->GetWorldCapsule().radius;
	}
	if (fromHinge.Length() < doorWidth + bodyRadius + mCloseMargin)
	{
		return;
	}

	mTargetDoor = mDoorToClose;
	mDoorToClose = nullptr;
	mDoorAction = DoorAction::Closing;
	mActionTime = 0.0f;
	mIsCloseRequested = false;
	mNavMeshAgent->SetPaused(true);
}

void EnemyDoorHandler::UpdateClosing(float deltaTime)
{
	// 巡回以外へ移った場合は、閉めるのをやめてステートの動作に任せる。
	const EnemyStateType state = mEnemyAIController->GetCurrentState();
	if (!mTargetDoor || state != EnemyStateType::Patrol)
	{
		FinishAction();
		return;
	}

	mActionTime += deltaTime;
	FaceDoor(*mTargetDoor);

	// 振り返り終えてから閉め始める。
	if (!mIsCloseRequested && mActionTime >= mCloseTurnTime)
	{
		mTargetDoor->RequestClose(mCloseAngularSpeed);
		mIsCloseRequested = true;
	}

	// 閉め終えた、プレイヤーに止められた、または時間がかかりすぎた場合は歩き出す。
	if ((mIsCloseRequested && !mTargetDoor->IsClosingByRequest()) || mActionTime >= mCloseTimeout)
	{
		FinishAction();
	}
}

void EnemyDoorHandler::FinishAction()
{
	mDoorAction = DoorAction::None;
	mTargetDoor = nullptr;
	mIsRushing = false;
	mNavMeshAgent->SetPaused(false);
}

DoorBehaviour* EnemyDoorHandler::FindDoorOnPath(float& outDistance) const
{
	const std::vector<Vector3>& path = mNavMeshAgent->GetPath();
	const size_t pathIndex = mNavMeshAgent->GetCurrentPathIndex();
	if (pathIndex >= path.size())
	{
		return nullptr;
	}

	// 今の位置から、まだ通っていない通過地点を順にたどった折れ線を、見つける距離の分だけ調べる。
	DoorBehaviour* nearestDoor = nullptr;
	float nearestDistance = mDetectDistance;
	float travelled = 0.0f;
	Vector3 segmentStart = mTransform->GetWorldPosition();
	for (size_t index = pathIndex; index < path.size() && travelled <= mDetectDistance; ++index)
	{
		const Vector3 segmentEnd = path[index];
		Vector3 segment = segmentEnd - segmentStart;
		segment.y = 0.0f;
		const float segmentLength = segment.Length();
		if (segmentLength <= MathUtility::ZeroEpsilon)
		{
			segmentStart = segmentEnd;
			continue;
		}
		segment /= segmentLength;

		for (DoorBehaviour* door : mDoors)
		{
			DirectX::BoundingOrientedBox closedBox;
			if (!door || !door->GetOwner()->IsActive() || !door->TryGetClosedWorldBox(closedBox))
			{
				continue;
			}
			// 経路の点は床の高さにあり、板の箱の下端より下のことがあるため、高さを箱の中心にそろえて水平に調べる。
			const Vector3 origin(segmentStart.x, closedBox.Center.y, segmentStart.z);
			float hitDistance = 0.0f;
			if (!closedBox.Intersects(origin, segment, hitDistance) || hitDistance > segmentLength)
			{
				continue;
			}
			const float doorDistance = travelled + hitDistance;
			if (doorDistance <= nearestDistance)
			{
				nearestDistance = doorDistance;
				nearestDoor = door;
			}
		}

		travelled += segmentLength;
		segmentStart = segmentEnd;
	}

	outDistance = nearestDistance;
	return nearestDoor;
}

float EnemyDoorHandler::CalculateSideDistance(const DoorBehaviour& door, const Vector3& position)
{
	DirectX::BoundingOrientedBox closedBox;
	if (!door.TryGetClosedWorldBox(closedBox))
	{
		return 0.0f;
	}
	// 板の面の法線とのDot積で、板の中心からどちら側へどれだけ離れているかを求める。
	Vector3 fromCenter = position - Vector3(closedBox.Center);
	fromCenter.y = 0.0f;
	return fromCenter.Dot(CalculateDoorNormal(closedBox));
}

void EnemyDoorHandler::FaceDoor(const DoorBehaviour& door)
{
	DirectX::BoundingOrientedBox closedBox;
	if (door.TryGetClosedWorldBox(closedBox))
	{
		mEnemyMover->LookAtDirection(Vector3(closedBox.Center) - mTransform->GetWorldPosition());
	}
}
