#include "SceneCameraController.h"

#include "GameObject.h"
#include "Transform.h"

#include <SimpleMath.h>
#include <algorithm>
#include <imgui.h>

using namespace DirectX::SimpleMath;

SceneCameraController::SceneCameraController(GameObject* owner, const int& updateOrder)
    : Component(owner, updateOrder)
{
    componentName = "SceneCameraController";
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

    if (GetAsyncKeyState('W') & 0x8000) movement += forward;
    if (GetAsyncKeyState('S') & 0x8000) movement -= forward;
    if (GetAsyncKeyState('D') & 0x8000) movement += right;
    if (GetAsyncKeyState('A') & 0x8000) movement -= right;
    if (GetAsyncKeyState('E') & 0x8000) movement += Vector3::UnitY;
    if (GetAsyncKeyState('Q') & 0x8000) movement -= Vector3::UnitY;

    if (movement.LengthSquared() <= 0.000001f)
    {
        return;
    }

    movement.Normalize();

    float currentSpeed = mMoveSpeed;
    if (GetAsyncKeyState(VK_SHIFT) & 0x8000)
    {
        currentSpeed *= mFastMultiplier;
    }

    mTransform->SetWorldPosition(
        mTransform->GetWorldPosition() +
        movement * currentSpeed * deltaTime);
}

void SceneCameraController::DebugComponent()
{
    ImGui::DragFloat("Move Speed", &mMoveSpeed, 0.1f, 0.1f, 100.0f);
    ImGui::DragFloat("Fast Multiplier", &mFastMultiplier, 0.1f, 1.0f, 20.0f);
    ImGui::DragFloat("Look Sensitivity", &mLookSensitivity, 0.01f, 0.01f, 2.0f);
    ImGui::TextUnformatted("RMB + Mouse: Look");
    ImGui::TextUnformatted("RMB + WASD: Move");
    ImGui::TextUnformatted("RMB + Q/E: Down/Up");
    ImGui::TextUnformatted("RMB + Shift: Fast Move");
}

nlohmann::json SceneCameraController::SaveComponent()
{
    nlohmann::json compJson;
    compJson["Type"] = componentName;
    compJson["MoveSpeed"] = mMoveSpeed;
    compJson["FastMultiplier"] = mFastMultiplier;
    compJson["LookSensitivity"] = mLookSensitivity;
    return compJson;
}

void SceneCameraController::LoadComponent(const nlohmann::json& compJson)
{
    mMoveSpeed = compJson.value("MoveSpeed", mMoveSpeed);
    mFastMultiplier = compJson.value("FastMultiplier", mFastMultiplier);
    mLookSensitivity = compJson.value("LookSensitivity", mLookSensitivity);
}
