#include "LockerBehaviour.h"
#include "GameObject.h"
#include "FirstPersonCamera.h"
#include "Player/PlayerMover.h"
#include "Transform.h"
#include <algorithm>
#include <cmath>
#include <iostream>

LockerBehaviour::LockerBehaviour(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
	componentName = "LockerBehaviour";
}

void LockerBehaviour::Start()
{
	mTransform = mOwner ? mOwner->GetComponent<Transform>() : nullptr;
	if (!mTransform)
	{
		return;
	}
	//配置時のX・Z回転を保持し、Y回転だけを開閉処理で変更する
	mBaseRotationDegree = mTransform->QuaternionToEuler(mTransform->GetLocalRotation());

	if (mStartOpen)
	{
		mCurrentDegree = mOpenLockerDegree;
		mTargetAngle = mOpenLockerDegree;
		currentLockerState = LockerState::OPEN;
	}
	else
	{
		mCurrentDegree = mCloseDegree;
		mTargetAngle = mCloseDegree;
		currentLockerState = LockerState::CLOSE;
	}

	ApplyRotation(0.0f);

	//カメラ回転に必要な初期化
	{
		//ロッカーカメラ座標：保存済みUUIDがない場合は処理返す
		if (!mLockerCamTObj.Resolve())
		{
			std::cerr << "LockerBehaviour: LockerCameraPos reference could not be resolved. UUID: "
				<< mLockerCamTObj.GetUUID() << std::endl;
			return;
		}

		mLockerCameraTransform = mLockerCamTObj.Get()->GetComponent<Transform>();
		if (!mLockerCameraTransform)
		{
			std::cerr << "LockerBehaviour: LockerCameraPos GameObject is null." << std::endl;
			return;
		}


		//プレイヤーカメラ
		{
			if (!mFirstPersonCamObj.Resolve())
			{
				std::cerr << "LockerBehaviour: mFirstPersonCamObj reference could not be resolved. UUID: "
					<< mLockerCamTObj.GetUUID() << std::endl;
				return;
			}

			//Transform取得
			mFirstPersonCamT = mFirstPersonCamObj.Get()->GetComponent<Transform>();
			if (!mFirstPersonCamT)
			{
				std::cerr << "LockerBehaviour:mFirstPersonCamObj Transform is null." << std::endl;
				return;
			}
			
			//一人称カメラコンポーネント取得
			mFirstPersonCamComp = mFirstPersonCamObj.Get()->GetComponent<FirstPersonCamera>();
			if (!mFirstPersonCamComp)
			{
				std::cerr << "LockerBehaviour:mFirstPersonCamComp FirstPersonCamera is null." << std::endl;
				return;
			}
		}
	}
	
}

void LockerBehaviour::Update(float deltaTime)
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

	if (currentLockerState != LockerState::TRANSITION)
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

		if (mTargetAngle == mCloseDegree)
		{
			currentLockerState = LockerState::CLOSE;
		}
		else
		{
			currentLockerState = LockerState::OPEN;
			if (mPendingExit)
			{
				RequestExitCamera();
			}
		}
	}

}

/**
 * @brief 目標角度を設定
 *
 */
void LockerBehaviour::OnInteracted()
{
	//ロッカー内部から操作した場合は、扉が開き切ってから退出する
	if (mIsPlayerInside && !mIsCameraTransitioning)
	{
		mTargetAngle = mOpenLockerDegree;
		mAngularSpeed = std::abs(mOpenLockerDegree - mCloseDegree) / (std::max)(mOpenLockerDuration, 0.00001f);
		currentLockerState = LockerState::TRANSITION;
		mPendingExit = true;
		return;
	}

	bool requestCameraTransition = false;

	//遷移中に操作された場合は、現在目指している方向を反転する
	if (currentLockerState == LockerState::TRANSITION)
	{
		mTargetAngle = mTargetAngle == mCloseDegree ? mOpenLockerDegree : mCloseDegree;
	}
	else if (currentLockerState == LockerState::OPEN)
	{
		mTargetAngle = mCloseDegree;
	}
	else
	{
		mTargetAngle = mOpenLockerDegree;
		requestCameraTransition = true;
	}

	//開く方向が負でも回転速度自体は正の値にする
	mAngularSpeed = std::abs(mOpenLockerDegree - mCloseDegree) / (std::max)(mOpenLockerDuration, 0.00001f);
	currentLockerState = LockerState::TRANSITION;

	if (requestCameraTransition)
	{
		RequestTransitionCamera();
	}
}

/**
 * @brief 1人称カメラをロッカーの中のカメラ位置まで回転と移動させる準備
 *
 */
void LockerBehaviour::RequestTransitionCamera()
{
	if (mIsCameraTransitioning)
	{
		return;
	}


	DirectX::SimpleMath::Vector3 startScale;
	DirectX::SimpleMath::Matrix startWorldMatrix = mFirstPersonCamT->GetWorldMatrix();
	startWorldMatrix.Decompose(startScale, mCameraTransitionStartRotation, mCameraTransitionStartPosition);
	mOutsideCameraPosition = mCameraTransitionStartPosition;
	mOutsideCameraRotation = mCameraTransitionStartRotation;

	DirectX::SimpleMath::Vector3 targetScale;
	DirectX::SimpleMath::Matrix targetWorldMatrix = mLockerCameraTransform->GetWorldMatrix();
	targetWorldMatrix.Decompose(targetScale, mCameraTransitionTargetRotation, mCameraTransitionTargetPosition);

	mCameraTransitionElapsedTime = 0.0f;
	mIsCameraTransitioning = true;
	mIsExitingLocker = false;
	mFirstPersonCamComp->SetEnable(false);

	Transform* playerTransform = mFirstPersonCamT->GetParent();
	mPlayerMover = playerTransform && playerTransform->GetOwner() ? playerTransform->GetOwner()->GetComponent<PlayerMover>() : nullptr;
	if (mPlayerMover)
	{
		mPlayerMover->SetEnable(false);
	}
}

void LockerBehaviour::RequestExitCamera()
{
	if (mIsCameraTransitioning || !mFirstPersonCamT || !mFirstPersonCamComp)
	{
		return;
	}

	DirectX::SimpleMath::Vector3 startScale;
	DirectX::SimpleMath::Matrix startWorldMatrix = mFirstPersonCamT->GetWorldMatrix();
	startWorldMatrix.Decompose(startScale, mCameraTransitionStartRotation, mCameraTransitionStartPosition);
	mCameraTransitionTargetPosition = mOutsideCameraPosition;
	mCameraTransitionTargetRotation = mOutsideCameraRotation;
	mCameraTransitionElapsedTime = 0.0f;
	mIsCameraTransitioning = true;
	mIsExitingLocker = true;
	mPendingExit = false;
}

void LockerBehaviour::UpdateTransitionCamera(float deltaTime)
{
	if (!mIsCameraTransitioning || !mFirstPersonCamT)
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
		mIsCameraTransitioning = false;

		if (mIsExitingLocker)
		{
			mIsExitingLocker = false;
			mIsPlayerInside = false;
			mFirstPersonCamComp->SetEnable(true);
			if (mPlayerMover)
			{
				mPlayerMover->SetEnable(true);
			}

			//ロッカーから完全に出たら扉を閉じる
			mTargetAngle = mCloseDegree;
			mAngularSpeed = std::abs(mOpenLockerDegree - mCloseDegree) / (std::max)(mOpenLockerDuration, 0.00001f);
			currentLockerState = LockerState::TRANSITION;
		}
		else
		{
			mIsPlayerInside = true;

			//カメラがロッカー内へ完全に移動したら扉を閉じる
			mTargetAngle = mCloseDegree;
			mAngularSpeed = std::abs(mOpenLockerDegree - mCloseDegree) / (std::max)(mOpenLockerDuration, 0.00001f);
			currentLockerState = LockerState::TRANSITION;
		}
	}
}


void LockerBehaviour::DebugComponent()
{
	mFirstPersonCamObj.DebugGUI("Player Camera Object");
	mLockerCamTObj.DebugGUI("Locker Camera Object");
	//ImGui::Text("Camera UUID: %s", mLockerCamTObj.GetUUID().empty() ? "None" : mLockerCamTObj.GetUUID().c_str());

	if (ImGui::DragFloat("Open Angle", &mOpenLockerDegree, 1.0f, -180.0f, 180.0f) && currentLockerState == LockerState::OPEN)
	{
		mCurrentDegree = mOpenLockerDegree;
		mTargetAngle = mOpenLockerDegree;
	}

	if (ImGui::DragFloat("Close Angle", &mCloseDegree, 1.0f, -180.0f, 180.0f) && currentLockerState == LockerState::CLOSE)
	{
		mCurrentDegree = mCloseDegree;
		mTargetAngle = mCloseDegree;
	}

	ImGui::DragFloat("Open Duration", &mOpenLockerDuration, 0.05f, 0.01f, 10.0f);
	ImGui::DragFloat("Camera Transition Duration", &mCameraTransitionDuration, 0.05f, 0.01f, 10.0f);
	ImGui::Checkbox("Start Open", &mStartOpen);
	if (ImGui::Button("Transition Camera"))
	{
		RequestTransitionCamera();
	}

	const char* stateName = "Closed";
	if (currentLockerState == LockerState::OPEN)
	{
		stateName = "Open";
	}
	else if (currentLockerState == LockerState::TRANSITION)
	{
		stateName = "Transition";
	}
	ImGui::Text("State: %s", stateName);
	ImGui::Text("Player Inside: %s", mIsPlayerInside ? "true" : "false");

	if (ImGui::Button(currentLockerState == LockerState::OPEN ? "Close" : "Open"))
	{
		OnInteracted();
	}

}

void LockerBehaviour::LoadComponent(const nlohmann::json& compJson)
{
	mOpenLockerDegree = compJson.value("OpenAngle", mOpenLockerDegree);
	mCloseDegree = compJson.value("CloseAngle", mCloseDegree);

	mOpenLockerDuration = (std::max)(compJson.value("OpenDuration", mOpenLockerDuration), 0.01f);
	mCameraTransitionDuration = (std::max)(compJson.value("CameraTransitionDuration", mCameraTransitionDuration), 0.01f);
	mStartOpen = compJson.value("StartOpen", mStartOpen);
	mLockerCamTObj.SetUUID(compJson.value("LockerCamTObj", ""));
	mFirstPersonCamObj.SetUUID(compJson.value("PlayerCamObj", ""));

}

nlohmann::json LockerBehaviour::SaveComponent()
{
	nlohmann::json compJson;
	compJson["Type"] = componentName;
	compJson["OpenAngle"] = mOpenLockerDegree;
	compJson["CloseAngle"] = mCloseDegree;

	compJson["OpenDuration"] = mOpenLockerDuration;
	compJson["CameraTransitionDuration"] = mCameraTransitionDuration;
	compJson["StartOpen"] = mStartOpen;
	compJson["LockerCamTObj"] = mLockerCamTObj.GetUUID();
	compJson["PlayerCamObj"] = mFirstPersonCamObj.GetUUID();

	return compJson;
}
