#include "LockerBehaviour.h"
#include "GameObject.h"
#include "Transform.h"
#include <algorithm>
#include <cmath>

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
	// 閉じた状態を0度にする
	mClosedRotationDegree = mTransform->QuaternionToEuler(mTransform->GetLocalRotation());
	mClosedRotationDegree.y = mCloseDegree;

	if (mStartOpen)
	{
		mCurrentDegree = mOpenLockerDegree;
		mTargetAngle = mOpenLockerDegree;
		currentLockerState = LockerState::OPEN;
	}
	else
	{
		mCurrentDegree = 0.0f;
		mTargetAngle = 0.0f;
		currentLockerState = LockerState::CLOSE;
	}

	ApplyRotation(0.0f);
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

		DirectX::SimpleMath::Vector3 rotation = mClosedRotationDegree;
		rotation.y += mCurrentDegree;
		mTransform->SetLocalRotation(rotation);
		return;
	}

	//目標までの角度を求める
	const float angleDifference = mTargetAngle - mCurrentDegree;

	// 1フレームで進む角度だけ計算
	const float angleStep = mAngularSpeed * deltaTime;


	mCurrentDegree += std::clamp(angleDifference, -angleStep, angleStep);

	//閉じた時の回転を基準にして、開閉角度だけを加える
	DirectX::SimpleMath::Vector3 rotation = mClosedRotationDegree;
	rotation.y += mCurrentDegree;
	mTransform->SetLocalRotation(rotation);

	// 到着判定
	if (std::abs(mTargetAngle - mCurrentDegree) <= 0.001f)
	{
		mCurrentDegree = mTargetAngle;

		if (mTargetAngle == 0.0f)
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
	mAngularSpeed = std::abs(mOpenLockerDegree) / (std::max)(mOpenLockerDuration, 0.00001f);
	currentLockerState = LockerState::TRANSITION;
}

void LockerBehaviour::DebugComponent()
{
	ImGui::DragFloat("Open Angle", &mOpenLockerDegree, 1.0f, -180.0f, 180.0f);
	ImGui::DragFloat("Close Angle", &mCloseDegree, 1.0f, -180.0f, 180.0f);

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
}

nlohmann::json LockerBehaviour::SaveComponent()
{
	nlohmann::json compJson;
	compJson["Type"] = componentName;
	compJson["OpenAngle"] = mOpenLockerDegree;
	compJson["CloseAngle"] = mCloseDegree;

	compJson["OpenDuration"] = mOpenLockerDuration;
	compJson["StartOpen"] = mStartOpen;
	return compJson;
}
