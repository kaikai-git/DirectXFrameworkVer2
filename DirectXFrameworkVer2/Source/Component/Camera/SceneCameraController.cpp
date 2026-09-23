#include "SceneCameraController.h"

#include "GameObject.h"
#include "Transform.h"
#include "DebugInput.h"

#include <SimpleMath.h>
#include <algorithm>
#include <imgui.h>

using namespace DirectX::SimpleMath;

/**
 * @brief 設定値と確認専用値を登録し、InspectorとJSONで定義を共有する
 * @param owner 所有するゲームオブジェクト
 * @param updateOrder 更新順序
 */
SceneCameraController::SceneCameraController(GameObject* owner, const int& updateOrder)
    : Component(owner, updateOrder)
{
	// 設定値の表示と永続化を同じ定義にまとめ、親クラスのPropertyにも追加する。
	RegisterFloatProperty("MoveSpeed", "Move Speed", mMoveSpeed, 0.1f, 0.1f, 100.0f);
	RegisterFloatProperty("FastMultiplier", "Fast Multiplier", mFastMultiplier, 0.1f, 1.0f, 20.0f);
	RegisterFloatProperty("LookSensitivity", "Look Sensitivity", mLookSensitivity, 0.01f, 0.01f, 2.0f);

}

void SceneCameraController::Start()
{
    mTransform = mOwner->GetComponent<Transform>();
    if (!mTransform)
    {
        mTransform = mOwner->AddComponent<Transform>();
    }

    const Vector3 euler =  mTransform->QuaternionToEuler(mTransform->GetLocalRotation());

    mPitch = euler.x;
    mYaw = euler.y;
}

void SceneCameraController::Update(float deltaTime)
{
    if (!mTransform)
    {
        return;
    }

    if (!DebugInput::GetEnabled() || !mAcceptInput)
    {
        mIsRotating = false;
        return;
    }

    const bool rightMouseDown =
        (GetAsyncKeyState(VK_RBUTTON) & 0x8000) != 0;

    if (!rightMouseDown)
    {
        mIsRotating = false;
        return;
    }

    if (!mIsRotating &&
        ImGui::GetCurrentContext() &&
        ImGui::GetIO().WantCaptureMouse)
    {
        return;
    }

    if (!mIsRotating)
    {
        GetCursorPos(&mMouseAnchor);
        mIsRotating = true;
    }
    else
    {
        POINT currentMouse{};
        GetCursorPos(&currentMouse);

        const float mouseDeltaX =
            static_cast<float>(currentMouse.x - mMouseAnchor.x);
        const float mouseDeltaY =
            static_cast<float>(currentMouse.y - mMouseAnchor.y);

        mYaw += mouseDeltaX * mLookSensitivity;
        mPitch += mouseDeltaY * mLookSensitivity;
        mPitch = std::clamp(mPitch, -89.0f, 89.0f);

        mTransform->SetLocalRotation(mPitch, mYaw, 0.0f);

        SetCursorPos(mMouseAnchor.x, mMouseAnchor.y);
    }

    const Quaternion rotation = mTransform->GetLocalRotation();
    const Matrix rotationMatrix = Matrix::CreateFromQuaternion(rotation);

    Vector3 forward = Vector3::TransformNormal(Vector3::UnitZ, rotationMatrix);
    Vector3 right = Vector3::TransformNormal(Vector3::UnitX, rotationMatrix);
    Vector3 movement = Vector3::Zero;

    if (DebugInput::GetKeyPress(VK_W)) movement += forward;
    if (DebugInput::GetKeyPress(VK_S)) movement -= forward;
    if (DebugInput::GetKeyPress(VK_D)) movement += right;
    if (DebugInput::GetKeyPress(VK_A)) movement -= right;
    if (DebugInput::GetKeyPress(VK_E)) movement += Vector3::UnitY;
    if (DebugInput::GetKeyPress(VK_Q)) movement -= Vector3::UnitY;

    if (movement.LengthSquared() <= 0.000001f)
    {
        return;
    }

    movement.Normalize();

    float currentSpeed = mMoveSpeed;
    if (DebugInput::GetKeyPress(VK_SHIFT))
    {
        currentSpeed *= mFastMultiplier;
    }

    mTransform->SetWorldPosition(
        mTransform->GetWorldPosition() +
        movement * currentSpeed * deltaTime);
}

void SceneCameraController::SetAcceptInput(bool acceptInput)
{
    mAcceptInput = acceptInput;
    if (!mAcceptInput)
    {
        mIsRotating = false;
    }
}

void SceneCameraController::DebugComponent()
{
	Component::DebugComponent();
    ImGui::TextUnformatted("RMB + Mouse: Look");
    ImGui::TextUnformatted("RMB + WASD: Move");
    ImGui::TextUnformatted("RMB + Q/E: Down/Up");
    ImGui::TextUnformatted("RMB + Shift: Fast Move");
}
