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

	//プレイヤーオブジェクトを探し、そのゲームオブジェクトの子オブジェクトにする
	GameObject* player = SceneManager::GetInstance().GetCurrentScene()->FindGameObject("Player");	//オブジェクト名で検索するの良くないかも
	if (player)
	{
		playerTransform = player->GetComponent<Transform>();
		if (playerTransform && transform->GetParent() != playerTransform)
		{
			transform->SetParent(playerTransform,false);
		}
	}

	// GUIなどですでに親子設定されている場合はこちらを優先する
	if (transform->GetParent())
	{
		playerTransform = transform->GetParent();
	}

	//カメラの上下角度を取得
	const Vector3 cameraEuler = transform->QuaternionToEuler(transform->GetLocalRotation());
	pitch = cameraEuler.x;

	//プレイヤーの左右角度を取得
	const Quaternion yawSource = playerTransform ? playerTransform->GetLocalRotation() : transform->GetLocalRotation();
	yaw = transform->QuaternionToEuler(yawSource).y;
}

void FirstPersonCamera::Update(float deltaTime)
{
	if (!GetEnable() || !transform)
	{
		return;
	}

	const DirectX::XMFLOAT2 lookInput = InputAction::GetVector2(LOOK);
	yaw += lookInput.x * lookSpeed * deltaTime;

	const float pitchDirection = invertY ? 1.0f : -1.0f;
	pitch += lookInput.y * lookSpeed * pitchDirection * deltaTime;
	pitch = std::clamp(pitch, minPitch, maxPitch);

	if (playerTransform)
	{
		// 水平回転はプレイヤーへ適用し、移動方向と視線方向を一致させる
		playerTransform->SetLocalRotation(0.0f, yaw, 0.0f);

		// 上下回転は子カメラだけへ適用する
		transform->SetLocalRotation(pitch, 0.0f, 0.0f);
	}
	else
	{
		// 親がない場合も単体の一人称カメラとして動作させる
		transform->SetLocalRotation(pitch, yaw, 0.0f);
	}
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
