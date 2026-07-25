#include "FirstPersonCamera.h"
#include "InputAction.h"
#include "Transform.h"
#include "GameObject.h"
#include <algorithm>

FirstPersonCamera::FirstPersonCamera(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
	componentName = "FirstPersonCamera";
}

void FirstPersonCamera::Start()
{
	transform = mOwner->GetComponent<Transform>();
	if (!transform)
	{
		transform = mOwner->AddComponent<Transform>();
	}

	const Vector3 currentEuler =
		transform->QuaternionToEuler(transform->GetLocalRotation());
	pitch = currentEuler.x;
	yaw = currentEuler.y;

	//プレイヤーオブジェクトを探し、そのゲームオブジェクトの子オブジェクトにする
	GameObject* player = SceneManager::GetInstance().GetCurrentScene()->FindGameObject("Player");
	if (player)
	{
		Transform* playerTransform = player->GetComponent<Transform>();
		if (playerTransform && transform->GetParent() != playerTransform)
		{
			transform->SetParent(playerTransform);
		}
	}
}

void FirstPersonCamera::Update(float deltaTime)
{
	if (!transform)
	{
		return;
	}

	const DirectX::XMFLOAT2 lookInput = InputAction::GetVector2(LOOK);
	yaw += lookInput.x * lookSpeed * deltaTime;

	const float pitchDirection = invertY ? 1.0f : -1.0f;
	pitch += lookInput.y * lookSpeed * pitchDirection * deltaTime;
	pitch = std::clamp(pitch, minPitch, maxPitch);

	transform->SetLocalRotation(pitch, yaw, 0.0f);
}

void FirstPersonCamera::DebugComponent()
{
	ImGui::DragFloat("Look Speed", &lookSpeed, 1.0f, 1.0f, 720.0f);
	ImGui::DragFloat("Min Pitch", &minPitch, 1.0f, -89.0f, maxPitch);
	ImGui::DragFloat("Max Pitch", &maxPitch, 1.0f, minPitch, 89.0f);
	ImGui::Checkbox("Invert Y", &invertY);
}

nlohmann::json FirstPersonCamera::SaveComponent()
{
	nlohmann::json compJson;
	compJson["Type"] = componentName;
	compJson["LookSpeed"] = lookSpeed;
	compJson["MinPitch"] = minPitch;
	compJson["MaxPitch"] = maxPitch;
	compJson["InvertY"] = invertY;
	return compJson;
}

void FirstPersonCamera::LoadComponent(const nlohmann::json& compJson)
{
	lookSpeed = compJson.value("LookSpeed", lookSpeed);
	minPitch = compJson.value("MinPitch", minPitch);
	maxPitch = compJson.value("MaxPitch", maxPitch);
	invertY = compJson.value("InvertY", invertY);
}
