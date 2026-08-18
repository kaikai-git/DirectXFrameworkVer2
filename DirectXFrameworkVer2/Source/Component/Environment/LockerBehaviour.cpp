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

	if (currentLockerState == LockerState::OPEN)
	{
		mCurrentDegree = mOpenLockerDegree;
	}
	else if (currentLockerState == LockerState::CLOSE)
	{
		mCurrentDegree = 0.0f;
	}
}

void LockerBehaviour::Update(float deltaTime)
{
	ApplyRotation(deltaTime);
}

void LockerBehaviour::ApplyRotation(float deltaTime)
{
	if (currentLockerState != LockerState::TRANSITION)return;	//遷移中以外は受けつけない	

	//指定時間かけて、指定角度まで開く
	const float angleDifference = targetAngle - mCurrentDegree;

	// 1フレームで進む角度だけ計算
	const float angleStep = mAngularSpeed * deltaTime;


	mCurrentDegree += std::clamp(angleDifference,-angleStep,angleStep);

	//// Transformへ反映
	//auto rotation = mClosedRotation;
	//rotation.y += mCurrentDegree;

	mTransform->SetLocalRotation(0.0f,mCurrentDegree,0.0f);

	// 到着判定
	if (std::abs(targetAngle - mCurrentDegree) <= 0.001f)
	{
		mCurrentDegree = targetAngle;

		if (targetAngle == 0.0f)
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
	if (currentLockerState == LockerState::TRANSITION)return;	//遷移中は入力受けない
	//ロッカーが既に開いている時
	if (currentLockerState == LockerState::OPEN)
	{
		targetAngle =  0.0f;
	}
	else if(currentLockerState == LockerState::CLOSE)
	{
		targetAngle = mOpenLockerDegree;
	}

	mAngularSpeed = mOpenLockerDegree / (std::max)(mOpenLockerDuration,0.00001f);
	currentLockerState = LockerState::TRANSITION;
}

void LockerBehaviour::DebugComponent()
{
	ImGui::DragFloat("Open Angle", &mOpenLockerDegree, 1.0f, -180.0f, 180.0f);
	ImGui::DragFloat("Open Duration", &mOpenLockerDuration, 0.05f, 0.01f, 10.0f);
	//ImGui::Checkbox("Start Open", &mStartOpen);
	//ImGui::Text("State: %s", mIsOpen ? "Open" : "Closed");

	if (ImGui::Button)
	{
		OnInteracted();
	}
}

void LockerBehaviour::LoadComponent(const nlohmann::json& compJson)
{
	mOpenLockerDegree = compJson.value("OpenAngle", mOpenLockerDegree);
	mOpenLockerDuration = (std::max)(compJson.value("OpenDuration", mOpenLockerDuration), 0.01f);
	//mStartOpen = compJson.value("StartOpen", mStartOpen);
}

nlohmann::json LockerBehaviour::SaveComponent()
{
	nlohmann::json compJson;
	compJson["Type"] = componentName;
	compJson["OpenAngle"] = mOpenLockerDegree;
	compJson["OpenDuration"] = mOpenLockerDuration;
	//compJson["StartOpen"] = mStartOpen;
	return compJson;
}

