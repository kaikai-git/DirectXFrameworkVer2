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
	if (mIsDeathCameraPlaying)
	{
		UpdateDeathCamera(deltaTime);
		return;
	}
	if (mIsDead)
	{
		return;
	}

	if (!GetEnable() || !transform)
	{
		return;
	}

	const DirectX::XMFLOAT2 lookInput = InputAction::GetVector2(LOOK);
	const DirectX::XMFLOAT2 mouseLookInput = InputAction::GetVector2(MOUSE_LOOK);
	yaw += lookInput.x * lookSpeed * deltaTime + mouseLookInput.x * mouseLookSensitivity;

	const float pitchDirection = invertY ? 1.0f : -1.0f;
	pitch += (lookInput.y * lookSpeed * deltaTime + mouseLookInput.y * mouseLookSensitivity) * pitchDirection;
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

/**
 * @brief 死亡した瞬間に呼ぶ
 *アニメーションのパラメータ設定
 */
void FirstPersonCamera::RequestDeathCamera()
{
	if (!transform || mIsDeathCameraPlaying || mIsDead) return;
	mDeathStartPosition = transform->GetLocalPosition();
	mDeathTargetPosition = mDeathStartPosition + DirectX::SimpleMath::Vector3(0.0f, -mDeathDropDistance, 0.0f);
	mDeathStartRotation = transform->QuaternionToEuler(transform->GetLocalRotation());
	mDeathTargetRotation = mDeathStartRotation;
	mDeathTargetRotation.z += mDeathRollAngle;
	mDeathElapsedTime = 0.0f;
	mIsDeathCameraPlaying = true;
}

void FirstPersonCamera::UpdateDeathCamera(float deltaTime)
{
	if (!transform) return;
	mDeathElapsedTime += deltaTime;
	const float progress = std::clamp(mDeathElapsedTime / (std::max)(mDeathTransitionDuration, 0.0001f), 0.0f, 1.0f);
	const float smoothProgress = progress * progress * (3.0f - 2.0f * progress);
	transform->SetLocalPosition(DirectX::SimpleMath::Vector3::Lerp(mDeathStartPosition, mDeathTargetPosition, smoothProgress));
	transform->SetLocalRotation(DirectX::SimpleMath::Vector3::Lerp(mDeathStartRotation, mDeathTargetRotation, smoothProgress));
	if (progress >= 1.0f)
	{
		mIsDeathCameraPlaying = false;
		mIsDead = true;
	}
}

void FirstPersonCamera::DebugComponent()
{
	ImGui::DragFloat("Look Speed", &lookSpeed, 1.0f, 1.0f, 720.0f);
	ImGui::DragFloat("Mouse Look Sensitivity", &mouseLookSensitivity, 0.01f, 0.01f, 2.0f);
	ImGui::DragFloat("Min Pitch", &minPitch, 1.0f, -89.0f, maxPitch);
	ImGui::DragFloat("Max Pitch", &maxPitch, 1.0f, minPitch, 89.0f);
	ImGui::Checkbox("Invert Y", &invertY);
	ImGui::DragFloat("Death Drop Distance", &mDeathDropDistance, 0.1f, 0.0f, 20.0f);
	ImGui::DragFloat("Death Roll Angle", &mDeathRollAngle, 1.0f, -180.0f, 180.0f);
	ImGui::DragFloat("Death Transition Duration", &mDeathTransitionDuration, 0.05f, 0.01f, 10.0f);
}

nlohmann::json FirstPersonCamera::SaveComponent()
{
	nlohmann::json compJson;
	compJson["Type"] = componentName;
	compJson["LookSpeed"] = lookSpeed;
	compJson["MouseLookSensitivity"] = mouseLookSensitivity;
	compJson["MinPitch"] = minPitch;
	compJson["MaxPitch"] = maxPitch;
	compJson["InvertY"] = invertY;
	compJson["DeathDropDistance"] = mDeathDropDistance;
	compJson["DeathRollAngle"] = mDeathRollAngle;
	compJson["DeathTransitionDuration"] = mDeathTransitionDuration;
	return compJson;
}

void FirstPersonCamera::LoadComponent(const nlohmann::json& compJson)
{
	lookSpeed = compJson.value("LookSpeed", lookSpeed);
	mouseLookSensitivity = (std::max)(compJson.value("MouseLookSensitivity", mouseLookSensitivity), 0.0f);
	minPitch = compJson.value("MinPitch", minPitch);
	maxPitch = compJson.value("MaxPitch", maxPitch);
	invertY = compJson.value("InvertY", invertY);
	mDeathDropDistance = compJson.value("DeathDropDistance", mDeathDropDistance);
	mDeathRollAngle = compJson.value("DeathRollAngle", mDeathRollAngle);
	mDeathTransitionDuration = (std::max)(compJson.value("DeathTransitionDuration", mDeathTransitionDuration), 0.01f);
}
