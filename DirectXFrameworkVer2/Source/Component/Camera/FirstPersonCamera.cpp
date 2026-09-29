#include "FirstPersonCamera.h"
#include "InputAction.h"
#include "Transform.h"
#include "GameObject.h"
#include <algorithm>

/**
 * @brief 設定値と確認専用値を登録し、InspectorとJSONで定義を共有する
 * @param owner 所有するゲームオブジェクト
 * @param updateOrder 更新順序
 */
FirstPersonCamera::FirstPersonCamera(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
	// 設定値の表示と永続化を同じ定義にまとめ、親クラスのPropertyにも追加する。
	RegisterFloatProperty("LookSpeed", "Look Speed", lookSpeed, 1.0f, 1.0f, 720.0f);
	RegisterFloatProperty("MouseLookSensitivity", "Mouse Look Sensitivity", mouseLookSensitivity, 0.01f, 0.0f, 2.0f);
	RegisterFloatProperty("MinPitch", "MinPitch", minPitch, 0.1f, 0.0f, 0.0f, PropertyFlags::Serialize);
	RegisterFloatProperty("MaxPitch", "MaxPitch", maxPitch, 0.1f, 0.0f, 0.0f, PropertyFlags::Serialize);
	RegisterBoolProperty("InvertY", "Invert Y", invertY);
	RegisterFloatProperty("DeathDropDistance", "Death Drop Distance", mDeathDropDistance, 0.1f, 0.0f, 20.0f);
	RegisterFloatProperty("DeathRollAngle", "Death Roll Angle", mDeathRollAngle, 1.0f, -180.0f, 180.0f);
	RegisterFloatProperty("DeathTransitionDuration", "Death Transition Duration", mDeathTransitionDuration, 0.05f, 0.01f, 10.0f);

}

void FirstPersonCamera::StartRuntime()
{
	if (!mTransform) return;

	//プレイヤーオブジェクトを探し、そのゲームオブジェクトの子オブジェクトにする
	GameObject* player = SceneManager::GetInstance().GetCurrentScene()->FindGameObject("Player");	//オブジェクト名で検索するの良くないかも
	if (player)
	{
		playerTransform = player->GetComponent<Transform>();
		if (playerTransform && mTransform->GetParent() != playerTransform)
		{
			mTransform->SetParent(playerTransform,false);
		}
	}

	// GUIなどですでに親子設定されている場合はこちらを優先する
	if (mTransform->GetParent())
	{
		playerTransform = mTransform->GetParent();
	}

	//カメラの上下角度を取得
	const Vector3 cameraEuler = mTransform->QuaternionToEuler(mTransform->GetLocalRotation());
	pitch = cameraEuler.x;

	//プレイヤーの左右角度を取得
	const Quaternion yawSource = playerTransform ? playerTransform->GetLocalRotation() : mTransform->GetLocalRotation();
	yaw = mTransform->QuaternionToEuler(yawSource).y;
}

void FirstPersonCamera::UpdateRuntime(float deltaTime)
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

	if (!GetEnable() || !mTransform)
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
		mTransform->SetLocalRotation(pitch, 0.0f, 0.0f);
	}
	else
	{
		// 親がない場合も単体の一人称カメラとして動作させる
		mTransform->SetLocalRotation(pitch, yaw, 0.0f);
	}
}

/**
 * @brief 死亡した瞬間に呼ぶ
 *アニメーションのパラメータ設定
 */
void FirstPersonCamera::RequestDeathCamera()
{
	if (!mTransform || mIsDeathCameraPlaying || mIsDead) return;
	mDeathStartPosition = mTransform->GetLocalPosition();
	mDeathTargetPosition = mDeathStartPosition + DirectX::SimpleMath::Vector3(0.0f, -mDeathDropDistance, 0.0f);
	mDeathStartRotation = mTransform->QuaternionToEuler(mTransform->GetLocalRotation());
	mDeathTargetRotation = mDeathStartRotation;
	mDeathTargetRotation.z += mDeathRollAngle;
	mDeathElapsedTime = 0.0f;
	mIsDeathCameraPlaying = true;
}

void FirstPersonCamera::UpdateDeathCamera(float deltaTime)
{
	if (!mTransform) return;
	mDeathElapsedTime += deltaTime;
	const float progress = std::clamp(mDeathElapsedTime / (std::max)(mDeathTransitionDuration, 0.0001f), 0.0f, 1.0f);
	const float smoothProgress = progress * progress * (3.0f - 2.0f * progress);
	mTransform->SetLocalPosition(DirectX::SimpleMath::Vector3::Lerp(mDeathStartPosition, mDeathTargetPosition, smoothProgress));
	mTransform->SetLocalRotation(DirectX::SimpleMath::Vector3::Lerp(mDeathStartRotation, mDeathTargetRotation, smoothProgress));
	if (progress >= 1.0f)
	{
		mIsDeathCameraPlaying = false;
		mIsDead = true;
	}
}

void FirstPersonCamera::DebugComponent()
{
	Component::DebugComponent();
	// 上下の限界角は互いに依存するため、現在値を使う編集制約を維持する。
    const bool minChanged = ImGui::DragFloat("Min Pitch", &minPitch, 1.0f, -89.0f, maxPitch);
    const bool maxChanged = ImGui::DragFloat("Max Pitch", &maxPitch, 1.0f, minPitch, 89.0f);
    if (minChanged) GetProperties().NotifyUserEdited("MinPitch");
    if (maxChanged) GetProperties().NotifyUserEdited("MaxPitch");
}

/** @brief 最終の上下角度を検証し、不正な相互範囲を実体へ適用しない */
bool FirstPersonCamera::ValidateProperties(const nlohmann::json& values, std::string& error) const
{
    const float minimum = values.value("MinPitch", minPitch);
    const float maximum = values.value("MaxPitch", maxPitch);
    if (minimum < -89.0f || maximum > 89.0f || minimum > maximum)
    {
        error = "視点の上下角度範囲が不正です";
        return false;
    }
    return true;
}
