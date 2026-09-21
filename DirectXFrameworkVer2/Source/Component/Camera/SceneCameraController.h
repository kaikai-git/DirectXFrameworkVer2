#pragma once

#include "Component.h"
#include <Windows.h>

class Transform;

/**
 * @brief UnityのSceneビューに近いフライカメラ操作を提供する
 *
 * 右マウスドラッグで回転、WASDで前後左右、Q/Eで上下、
 * Shiftを押している間は高速移動する。
 */
class SceneCameraController : public Component
{
	DECLARE_COMPONENT(SceneCameraController)

public:
    SceneCameraController(GameObject* owner, const int& updateOrder = 0);

    void Start() override;
    void Update(float deltaTime) override;
    void DebugComponent() override;
    nlohmann::json SaveComponent() override;
    void LoadComponent(const nlohmann::json& compJson) override;
    void SetAcceptInput(bool acceptInput);

private:
    Transform* mTransform = nullptr;

    float mYaw = 0.0f;
    float mPitch = 0.0f;
    float mMoveSpeed = 8.0f;
    float mFastMultiplier = 4.0f;
    float mLookSensitivity = 0.15f;

    bool mIsRotating = false;
    bool mAcceptInput = false;
    POINT mMouseAnchor{};
};
