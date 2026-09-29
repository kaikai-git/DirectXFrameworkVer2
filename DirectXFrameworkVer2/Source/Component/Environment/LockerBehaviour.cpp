#include "LockerBehaviour.h"
#include "GameObject.h"
#include "FirstPersonCamera.h"
#include "Player/PlayerMover.h"
#include "Transform.h"
#include <algorithm>
#include <cmath>
#include <iostream>
#include "SoundManager.h"

LockerBehaviour::LockerBehaviour(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
	// 設定値の表示と永続化を同じ定義にまとめ、親クラスのPropertyにも追加する。
	RegisterFloatProperty("OpenAngle", "Open Angle", mOpenLockerDegree, 1.0f, -180.0f, 180.0f);
	RegisterFloatProperty("CloseAngle", "CloseAngle", mCloseDegree, 0.1f, 0.0f, 0.0f, PropertyFlags::Serialize);
	RegisterFloatProperty("OpenDuration", "Open Duration", mOpenLockerDuration, 0.05f, 0.01f, 10.0f);
	RegisterFloatProperty("CameraTransitionDuration", "Camera Transition Duration", mCameraTransitionDuration, 0.05f, 0.01f, 10.0f);
    RegisterGameObjectProperty("LockerCamTObj", "Locker Camera Object", mLockerCamTObj);
    RegisterGameObjectProperty("PlayerCamObj", "Player Camera Object", mFirstPersonCamObj, PropertyFlags::Debug | PropertyFlags::ReadOnly, ReferenceUsage::RuntimeOnly);

}

void LockerBehaviour::StartRuntime()
{
	if (!mTransform)
	{
		return;
	}
	//配置時のX・Z回転を保持し、Y回転だけを開閉処理で変更する
	mBaseRotationDegree = mTransform->QuaternionToEuler(mTransform->GetLocalRotation());
	mCurrentDegree = mCloseDegree;
	mTargetAngle = mCloseDegree;
	mLockerState = LockerState::CLOSED_OUTSIDE;

	ApplyRotation(0.0f);

	//カメラ回転に必要な初期化
	{
		//ロッカーカメラ座標：保存済みUUIDがない場合は処理返す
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
			return;
		}


		//プレイヤーカメラ
		{
			GameObject* firstPersonCameraObject = mFirstPersonCamObj.Get();
            // 全Instance共通のPlayer役割はComponent自身が解決し、PrefabへScene固有UUIDを保存しない。
            if (!firstPersonCameraObject && mOwner->GetScene())
            {
                for (auto* candidate : mOwner->GetScene()->GetAllGameObjects())
                {
                    if (!candidate->GetComponent<FirstPersonCamera>()) continue;
                    GameObject* ancestor = candidate;
                    while (ancestor && ancestor->GetTag() != Tag::PLAYER) ancestor = ancestor->GetParent();
                    if (ancestor || candidate->GetTag() == Tag::CAMERA)
                    {
                        firstPersonCameraObject = candidate;
                        mFirstPersonCamObj.Set(candidate);
                        break;
                    }
                }
            }
			if (!firstPersonCameraObject)
			{
				std::cerr << "LockerBehaviour: mFirstPersonCamObj reference could not be resolved. UUID: "
					<< mFirstPersonCamObj.GetUUID() << std::endl;
				return;
			}

			//Transform取得
			mFirstPersonCamT = firstPersonCameraObject->GetComponent<Transform>();
			if (!mFirstPersonCamT)
			{
				std::cerr << "LockerBehaviour:mFirstPersonCamObj Transform is null." << std::endl;
				return;
			}
			
			//一人称カメラコンポーネント取得
			mFirstPersonCamComp = firstPersonCameraObject->GetComponent<FirstPersonCamera>();
			if (!mFirstPersonCamComp)
			{
				std::cerr << "LockerBehaviour:mFirstPersonCamComp FirstPersonCamera is null." << std::endl;
				return;
			}

			Transform* playerTransform = mFirstPersonCamT->GetParent();
			mPlayerMover = playerTransform && playerTransform->GetOwner()
				? playerTransform->GetOwner()->GetComponent<PlayerMover>()
				: nullptr;
		}
	}
}

void LockerBehaviour::UpdateRuntime(float deltaTime)
{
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
	if (std::abs(mTargetAngle - mCurrentDegree) <= 0.001f)
	{
		mCurrentDegree = mTargetAngle;
		CompleteDoorTransition();
	}

}

/**
 * @brief 目標角度を設定
 *
 */
void LockerBehaviour::OnInteracted()
{
	//遷移中の操作は受け付けない
	if (mLockerState == LockerState::CLOSED_OUTSIDE)
	{
		if (!mTransform || !mFirstPersonCamT || !mFirstPersonCamComp || !mLockerCameraTransform)
		{
			std::cerr << "LockerBehaviour: camera transition references are not ready." << std::endl;
			return;
		}

		SetPlayerControlEnabled(false);

		DirectX::SimpleMath::Vector3 outsideScale;
		DirectX::SimpleMath::Matrix outsideWorldMatrix = mFirstPersonCamT->GetWorldMatrix();
		outsideWorldMatrix.Decompose(outsideScale, mOutsideCameraRotation, mOutsideCameraPosition);

		BeginDoorTransition(mOpenLockerDegree, LockerState::OPENING_FOR_ENTRY);
		return;
	}

	if (mLockerState == LockerState::CLOSED_INSIDE)
	{
		BeginDoorTransition(mOpenLockerDegree, LockerState::OPENING_FOR_EXIT);
	}
}

bool LockerBehaviour::IsDoorTransitioning() const
{
	return mLockerState == LockerState::OPENING_FOR_ENTRY ||
		mLockerState == LockerState::CLOSING_AFTER_ENTRY ||
		mLockerState == LockerState::OPENING_FOR_EXIT ||
		mLockerState == LockerState::CLOSING_AFTER_EXIT;
}

bool LockerBehaviour::IsCameraTransitioning() const
{
	return mLockerState == LockerState::MOVING_INSIDE ||
		mLockerState == LockerState::MOVING_OUTSIDE;
}

void LockerBehaviour::BeginDoorTransition(float targetAngle, LockerState transitionState)
{
	mTargetAngle = targetAngle;
	mAngularSpeed = std::abs(mOpenLockerDegree - mCloseDegree) /
		(std::max)(mOpenLockerDuration, 0.00001f);
	mLockerState = transitionState;

	const bool isOpening = transitionState == LockerState::OPENING_FOR_ENTRY ||
		transitionState == LockerState::OPENING_FOR_EXIT;
	const SE_LABEL soundLabel = isOpening ? SE_LABEL::OPEN_LOCKER : SE_LABEL::CLOSE_LOCKER;
	SoundManager::GetInstance().PlaySE(soundLabel);
}

void LockerBehaviour::CompleteDoorTransition()
{
	switch (mLockerState)
	{
	case LockerState::OPENING_FOR_ENTRY:
		BeginCameraTransition(false);
		break;

	case LockerState::CLOSING_AFTER_ENTRY:
		mLockerState = LockerState::CLOSED_INSIDE;
		break;

	case LockerState::OPENING_FOR_EXIT:
		BeginCameraTransition(true);
		break;

	case LockerState::CLOSING_AFTER_EXIT:
		mLockerState = LockerState::CLOSED_OUTSIDE;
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
	if (mLockerState != LockerState::CLOSED_OUTSIDE)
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
		mLockerState = LockerState::MOVING_OUTSIDE;
	}
	else
	{
		DirectX::SimpleMath::Vector3 targetScale;
		DirectX::SimpleMath::Matrix targetWorldMatrix = mLockerCameraTransform->GetWorldMatrix();
		targetWorldMatrix.Decompose(targetScale, mCameraTransitionTargetRotation, mCameraTransitionTargetPosition);
		mLockerState = LockerState::MOVING_INSIDE;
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
	const float duration = (std::max)(mCameraTransitionDuration, 0.0001f);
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
	if (mLockerState == LockerState::MOVING_INSIDE)
	{
		BeginDoorTransition(mCloseDegree, LockerState::CLOSING_AFTER_ENTRY);
	}
	else if (mLockerState == LockerState::MOVING_OUTSIDE)
	{
		BeginDoorTransition(mCloseDegree, LockerState::CLOSING_AFTER_EXIT);
	}
}

void LockerBehaviour::SetPlayerControlEnabled(bool enabled)
{
	if (mFirstPersonCamComp)
	{
		mFirstPersonCamComp->SetEnable(enabled);
	}

	if (mPlayerMover)
	{
		mPlayerMover->SetEnable(enabled);
	}
}


void LockerBehaviour::DebugComponent()
{
	Component::DebugComponent();

    if (ImGui::DragFloat("Close Angle", &mCloseDegree, 1.0f, -180.0f, 180.0f))
    {
        GetProperties().NotifyUserEdited("CloseAngle");
        if (mLockerState == LockerState::CLOSED_OUTSIDE || mLockerState == LockerState::CLOSED_INSIDE)
        {
            mCurrentDegree = mCloseDegree;
            mTargetAngle = mCloseDegree;
        }
    }

	const char* stateName = "Closed Outside";
	switch (mLockerState)
	{
	case LockerState::OPENING_FOR_ENTRY: stateName = "Opening For Entry"; break;
	case LockerState::MOVING_INSIDE: stateName = "Moving Inside"; break;
	case LockerState::CLOSING_AFTER_ENTRY: stateName = "Closing After Entry"; break;
	case LockerState::CLOSED_INSIDE: stateName = "Closed Inside"; break;
	case LockerState::OPENING_FOR_EXIT: stateName = "Opening For Exit"; break;
	case LockerState::MOVING_OUTSIDE: stateName = "Moving Outside"; break;
	case LockerState::CLOSING_AFTER_EXIT: stateName = "Closing After Exit"; break;
	default: break;
	}
	ImGui::Text("State: %s", stateName);

	const bool canInteract = mLockerState == LockerState::CLOSED_OUTSIDE ||
		mLockerState == LockerState::CLOSED_INSIDE;
	ImGui::BeginDisabled(!canInteract);
	if (ImGui::Button(mLockerState == LockerState::CLOSED_INSIDE ? "Exit Locker" : "Enter Locker"))
	{
		OnInteracted();
	}
	ImGui::EndDisabled();
}

void LockerBehaviour::LoadComponent(const nlohmann::json& compJson)
{
	Component::LoadComponent(compJson);
	mLockerCamTObj.SetUUID(compJson.value("LockerCamTObj", ""));
	mFirstPersonCamObj.SetUUID(compJson.value("PlayerCamObj", ""));
}

nlohmann::json LockerBehaviour::SaveComponent()
{
	auto compJson = Component::SaveComponent();
	compJson["LockerCamTObj"] = mLockerCamTObj.GetUUID();

	return compJson;
}
