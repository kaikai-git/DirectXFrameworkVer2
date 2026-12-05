#include "LockerBehaviour.h"
#include "System/GameLoop/GameTime.h"
#include "Physics/MathUtility.h"
#include "GameObject.h"
#include "FirstPersonCamera.h"
#include "Player/PlayerMover.h"
#include "SceneManager.h"
#include "Transform.h"
#include <algorithm>
#include <cmath>
#include <iostream>
#include "SoundManager.h"
#include "CursorLock.h"

LockerBehaviour::LockerBehaviour(GameObject* owner, int updateOrder)
	: Component(owner, updateOrder)
{
	// 設定値の表示と永続化を同じ定義にまとめ、親クラスのPropertyにも追加する。
	RegisterFloatProperty("OpenAngle", "開いた状態の角度", mOpenLockerDegree, 1.0f, -180.0f, 180.0f);
	RegisterFloatProperty("CloseAngle", "閉じた状態の角度", mCloseDegree, 0.1f, 0.0f, 0.0f, PropertyFlags::Serialize);
	RegisterFloatProperty("OpenDuration", "開く時間 (秒)", mOpenLockerDuration, 0.05f, 0.01f, 10.0f);
	RegisterFloatProperty("CameraTransitionDuration", "カメラ切り替え時間 (秒)", mCameraTransitionDuration, 0.05f, 0.01f, 10.0f);
	RegisterGameObjectProperty("LockerCamTObj", "ロッカー内カメラオブジェクト", mLockerCamTObj);

}

/**
 * @brief ロッカー側のカメラ位置と扉角度を初期化し、プレイヤー参照は調査時に取得する
 */
void LockerBehaviour::StartRuntime()
{
	mFirstPersonCamT = nullptr;
	mFirstPersonCamComp = nullptr;
	mPlayerMover = nullptr;
	mLockerCameraTransform = nullptr;

	if (!mTransform)
	{
		return;
	}
	//配置時のX・Z回転を保持し、Y回転だけを開閉処理で変更する
	mBaseRotationDegree = mTransform->QuaternionToEuler(mTransform->GetLocalRotation());
	mCurrentDegree = mCloseDegree;
	mTargetAngle = mCloseDegree;
	mLockerState = LockerState::ClosedOutside;

	ApplyRotation(0.0f);

	//ロッカー内の目標位置は入室前に必要なので、プレイヤーの調査を待たずに解決する。
	GameObject* lockerCameraObject = mLockerCamTObj.Get();
	if (!lockerCameraObject)
	{
		std::cerr << "LockerBehaviour: LockerCameraPos reference could not be resolved. UUID: "
			<< mLockerCamTObj.GetUUID() << std::endl;
		return;
	}

	mLockerCameraTransform = lockerCameraObject->GetComponent<Transform>();
	if (!mLockerCameraTransform)
	{
		std::cerr << "LockerBehaviour: LockerCameraPos GameObject is null." << std::endl;
	}
}

void LockerBehaviour::UpdateRuntime()
{
	const float deltaTime = Time::GetDeltaTime();
	if (mLockerState != LockerState::ClosedOutside)
	{
		CursorLock::RequestLock();
	}
	ApplyRotation(deltaTime);
	UpdateTransitionCamera(deltaTime);
}

void LockerBehaviour::ApplyRotation(float deltaTime)
{
	if (!mTransform)
	{
		return;
	}

	if (!IsDoorTransitioning())
	{
		//開始時の状態やGUIで変更された設定もTransformへ反映する

		DirectX::SimpleMath::Vector3 rotation = mBaseRotationDegree;
		rotation.y = mCurrentDegree;
		mTransform->SetLocalRotation(rotation);
		return;
	}

	//目標までの角度を求める
	const float angleDifference = mTargetAngle - mCurrentDegree;

	// 1フレームで進む角度だけ計算
	const float angleStep = mAngularSpeed * deltaTime;


	mCurrentDegree += std::clamp(angleDifference, -angleStep, angleStep);

	//閉じた時の回転を基準にして、開閉角度だけを加える
	DirectX::SimpleMath::Vector3 rotation = mBaseRotationDegree;
	rotation.y = mCurrentDegree;
	mTransform->SetLocalRotation(rotation);

	// 到着判定
	if (std::abs(mTargetAngle - mCurrentDegree) <= MathUtility::ZeroEpsilon)
	{
		mCurrentDegree = mTargetAngle;
		CompleteDoorTransition();
	}

}

/**
 * @brief デバッグ操作では取得済みのプレイヤーを使い、未取得ならシーンから探して調査処理へ渡す
 */
void LockerBehaviour::OnInteracted()
{
	GameObject* player = mPlayerMover ? mPlayerMover->GetOwner() : nullptr;
	if (!player)
	{
		//引数なし操作でも名前変更の影響を受けないよう、Tagで使用者を特定する。
		if (Scene* scene = SceneManager::GetInstance().GetCurrentScene())
		{
			player = scene->FindGameObjectWithTag(Tag::Player);
		}
	}
	OnInteracted(player);
}

/**
 * @brief 調査したプレイヤーの移動とカメラを取得し、ロッカーの入退出を開始する
 * @param interactor 調査したプレイヤーのGameObject
 */
void LockerBehaviour::OnInteracted(GameObject* interactor)
{
	//入室中はカメラと操作の復元先を変えないため、別の調査者が来ても取得済みの参照を保持する。
	if (mLockerState == LockerState::ClosedOutside)
	{
		if (!interactor)
		{
			std::cerr << "LockerBehaviour: Player could not be found." << std::endl;
			return;
		}

		PlayerMover* playerMover = interactor->GetComponent<PlayerMover>();
		if (!playerMover)
		{
			std::cerr << "LockerBehaviour: PlayerMover could not be found." << std::endl;
			return;
		}

		Transform* cameraTransform = nullptr;
		FirstPersonCamera* cameraComponent = nullptr;
		//調査者の子だけを見ることで、別プレイヤーのカメラを誤って操作しない。
		cameraComponent = interactor->GetComponentInChildren<FirstPersonCamera>();
		if (cameraComponent)
		{
			cameraTransform = cameraComponent->GetOwner()->GetComponent<Transform>();
		}

		if (!cameraComponent || !cameraTransform)
		{
			std::cerr << "LockerBehaviour: Player camera or Transform could not be found." << std::endl;
			return;
		}

		//必要な参照がそろった場合だけ更新し、失敗時は入室状態へ進めない。
		mPlayerMover = playerMover;
		mFirstPersonCamT = cameraTransform;
		mFirstPersonCamComp = cameraComponent;
	}

	//扉やカメラの遷移中は開始可能な状態ではないため、重複した操作を受け付けない。
	if (mLockerState == LockerState::ClosedOutside)
	{
		if (!mTransform || !mFirstPersonCamT || !mFirstPersonCamComp || !mLockerCameraTransform)
		{
			std::cerr << "LockerBehaviour: camera transition references are not ready." << std::endl;
			return;
		}

		SetPlayerControlEnabled(false);

		//退出時に元の視点へ戻せるよう、入室前のカメラ姿勢をワールド座標で保持する。
		DirectX::SimpleMath::Vector3 outsideScale;
		DirectX::SimpleMath::Matrix outsideWorldMatrix = mFirstPersonCamT->GetWorldMatrix();
		outsideWorldMatrix.Decompose(outsideScale, mOutsideCameraRotation, mOutsideCameraPosition);

		BeginDoorTransition(mOpenLockerDegree, LockerState::OpeningForEntry);
		return;
	}

	if (mLockerState == LockerState::ClosedInside)
	{
		BeginDoorTransition(mOpenLockerDegree, LockerState::OpeningForExit);
	}
}

bool LockerBehaviour::IsDoorTransitioning() const
{
	return mLockerState == LockerState::OpeningForEntry ||
		mLockerState == LockerState::ClosingAfterEntry ||
		mLockerState == LockerState::OpeningForExit ||
		mLockerState == LockerState::ClosingAfterExit;
}

bool LockerBehaviour::IsCameraTransitioning() const
{
	return mLockerState == LockerState::MovingInside ||
		mLockerState == LockerState::MovingOutside;
}

void LockerBehaviour::BeginDoorTransition(float targetAngle, LockerState transitionState)
{
	mTargetAngle = targetAngle;
	mAngularSpeed = std::abs(mOpenLockerDegree - mCloseDegree) /
		(std::max)(mOpenLockerDuration, MathUtility::ZeroEpsilon);
	mLockerState = transitionState;

	const bool isOpening = transitionState == LockerState::OpeningForEntry ||
		transitionState == LockerState::OpeningForExit;
	const SELabel soundLabel = isOpening ? SELabel::OpenLocker : SELabel::CloseLocker;
	SoundManager::GetInstance().PlaySE(soundLabel);
}

void LockerBehaviour::CompleteDoorTransition()
{
	switch (mLockerState)
	{
	case LockerState::OpeningForEntry:
		BeginCameraTransition(false);
		break;

	case LockerState::ClosingAfterEntry:
		mLockerState = LockerState::ClosedInside;
		break;

	case LockerState::OpeningForExit:
		BeginCameraTransition(true);
		break;

	case LockerState::ClosingAfterExit:
		mLockerState = LockerState::ClosedOutside;
		SetPlayerControlEnabled(true);
		break;

	default:
		break;
	}
}

/**
 * @brief 1人称カメラをロッカーの中のカメラ位置まで回転と移動させる準備
 *
 */
void LockerBehaviour::RequestTransitionCamera()
{
	if (mLockerState != LockerState::ClosedOutside)
	{
		return;
	}

	OnInteracted();
}

void LockerBehaviour::BeginCameraTransition(bool moveOutside)
{
	if (!mFirstPersonCamT || !mFirstPersonCamComp || (!moveOutside && !mLockerCameraTransform))
	{
		return;
	}

	DirectX::SimpleMath::Vector3 startScale;
	DirectX::SimpleMath::Matrix startWorldMatrix = mFirstPersonCamT->GetWorldMatrix();
	startWorldMatrix.Decompose(startScale, mCameraTransitionStartRotation, mCameraTransitionStartPosition);

	if (moveOutside)
	{
		mCameraTransitionTargetPosition = mOutsideCameraPosition;
		mCameraTransitionTargetRotation = mOutsideCameraRotation;
		mLockerState = LockerState::MovingOutside;
	}
	else
	{
		DirectX::SimpleMath::Vector3 targetScale;
		DirectX::SimpleMath::Matrix targetWorldMatrix = mLockerCameraTransform->GetWorldMatrix();
		targetWorldMatrix.Decompose(targetScale, mCameraTransitionTargetRotation, mCameraTransitionTargetPosition);
		mLockerState = LockerState::MovingInside;
	}

	mCameraTransitionElapsedTime = 0.0f;
}

void LockerBehaviour::UpdateTransitionCamera(float deltaTime)
{
	if (!IsCameraTransitioning() || !mFirstPersonCamT)
	{
		return;
	}

	mCameraTransitionElapsedTime += deltaTime;
	const float duration = (std::max)(mCameraTransitionDuration, MathUtility::ZeroEpsilon);
	const float progress = std::clamp(mCameraTransitionElapsedTime / duration, 0.0f, 1.0f);
	const float smoothProgress = progress * progress * (3.0f - 2.0f * progress);

	//位置を更新
	const DirectX::SimpleMath::Vector3 worldPosition = DirectX::SimpleMath::Vector3::Lerp(
		mCameraTransitionStartPosition,
		mCameraTransitionTargetPosition,
		smoothProgress);

	//回転を更新
	const DirectX::SimpleMath::Quaternion worldRotation = DirectX::SimpleMath::Quaternion::Slerp(
		mCameraTransitionStartRotation,
		mCameraTransitionTargetRotation,
		smoothProgress);

	DirectX::SimpleMath::Matrix desiredWorldMatrix = DirectX::SimpleMath::Matrix::CreateFromQuaternion(worldRotation) *
		DirectX::SimpleMath::Matrix::CreateTranslation(worldPosition);
	DirectX::SimpleMath::Matrix desiredLocalMatrix = desiredWorldMatrix;
	if (Transform* parent = mFirstPersonCamT->GetParent())
	{
		desiredLocalMatrix = desiredWorldMatrix * parent->GetWorldMatrix().Invert();
	}

	DirectX::SimpleMath::Vector3 localScale;
	DirectX::SimpleMath::Quaternion localRotation;
	DirectX::SimpleMath::Vector3 localPosition;
	desiredLocalMatrix.Decompose(localScale, localRotation, localPosition);
	mFirstPersonCamT->SetLocalPosition(localPosition);
	mFirstPersonCamT->SetLocalRotation(mFirstPersonCamT->QuaternionToEuler(localRotation));

	if (progress >= 1.0f)
	{
		CompleteCameraTransition();
	}
}

void LockerBehaviour::CompleteCameraTransition()
{
	if (mLockerState == LockerState::MovingInside)
	{
		BeginDoorTransition(mCloseDegree, LockerState::ClosingAfterEntry);
	}
	else if (mLockerState == LockerState::MovingOutside)
	{
		BeginDoorTransition(mCloseDegree, LockerState::ClosingAfterExit);
	}
}

void LockerBehaviour::SetPlayerControlEnabled(bool enabled)
{
	if (mFirstPersonCamComp)
	{
		mFirstPersonCamComp->SetEnabled(enabled);
	}

	if (mPlayerMover)
	{
		mPlayerMover->SetEnabled(enabled);
	}
}


void LockerBehaviour::DebugComponent()
{
	Component::DebugComponent();

	if (ImGui::DragFloat("閉じた状態の角度", &mCloseDegree, 1.0f, -180.0f, 180.0f))
	{
		if (mLockerState == LockerState::ClosedOutside || mLockerState == LockerState::ClosedInside)
		{
			mCurrentDegree = mCloseDegree;
			mTargetAngle = mCloseDegree;
		}
	}

	const char* stateName = "Closed Outside";
	switch (mLockerState)
	{
	case LockerState::OpeningForEntry: stateName = "Opening For Entry"; break;
	case LockerState::MovingInside: stateName = "Moving Inside"; break;
	case LockerState::ClosingAfterEntry: stateName = "Closing After Entry"; break;
	case LockerState::ClosedInside: stateName = "Closed Inside"; break;
	case LockerState::OpeningForExit: stateName = "Opening For Exit"; break;
	case LockerState::MovingOutside: stateName = "Moving Outside"; break;
	case LockerState::ClosingAfterExit: stateName = "Closing After Exit"; break;
	default: break;
	}
	ImGui::Text("状態: %s", stateName);

	const bool canInteract = mLockerState == LockerState::ClosedOutside ||
		mLockerState == LockerState::ClosedInside;
	ImGui::BeginDisabled(!canInteract);
	if (ImGui::Button(mLockerState == LockerState::ClosedInside ? "ロッカーから出る" : "ロッカーに入る"))
	{
		OnInteracted();
	}
	ImGui::EndDisabled();
}
