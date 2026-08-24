#include "LockerBehaviour.h"
#include "GameObject.h"
#include "SceneManager.h"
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


	//保存済みUUIDがない場合は処理返す
	if (!mLockerCamTObj.Resolve())
	{
		std::cerr << "LockerBehaviour: LockerCameraPos reference could not be resolved. UUID: "
			<< mLockerCamTObj.GetUUID() << std::endl;
		return;
	}

	GameObject* lockerCameraObject = mLockerCamTObj.Get();

	if (!lockerCameraObject)
	{
		std::cerr << "LockerBehaviour: LockerCameraPos GameObject is null." << std::endl;
		return;
	}
}

void LockerBehaviour::Update(float deltaTime)
{
	ApplyRotation(deltaTime);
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
		}
	}

}

/**
 * @brief 目標角度を設定
 *
 */
void LockerBehaviour::OnInteracted()
{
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
	}

	//開く方向が負でも回転速度自体は正の値にする
	mAngularSpeed = std::abs(mOpenLockerDegree - mCloseDegree) / (std::max)(mOpenLockerDuration, 0.00001f);
	currentLockerState = LockerState::TRANSITION;
}

void LockerBehaviour::SetLockerCameraObject(GameObject* gameObject)
{
	mLockerCamTObj.Set(gameObject);
}

GameObject* LockerBehaviour::GetLockerCameraObject() const
{
	return mLockerCamTObj.Get();
}

void LockerBehaviour::DebugComponent()
{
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
	ImGui::Checkbox("Start Open", &mStartOpen);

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
	mStartOpen = compJson.value("StartOpen", mStartOpen);
	mLockerCamTObj.SetUUID(compJson.value("LockerCamTObj", ""));

}

nlohmann::json LockerBehaviour::SaveComponent()
{
	nlohmann::json compJson;
	compJson["Type"] = componentName;
	compJson["OpenAngle"] = mOpenLockerDegree;
	compJson["CloseAngle"] = mCloseDegree;

	compJson["OpenDuration"] = mOpenLockerDuration;
	compJson["StartOpen"] = mStartOpen;
	compJson["LockerCamTObj"] = mLockerCamTObj.GetUUID();
	return compJson;
}
