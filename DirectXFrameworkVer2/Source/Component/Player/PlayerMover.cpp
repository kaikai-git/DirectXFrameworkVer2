#include "PlayerMover.h"
#include "InputAction.h"
#include "Transform.h"
#include "GameObject.h"
#include <cmath>

PlayerMover::PlayerMover(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
	componentName = "PlayerMover";

}

void PlayerMover::Start()
{
	transform = mOwner->GetComponent<Transform>();
}

void PlayerMover::Update(float deltaTime)
{
    if (transform == nullptr)
    {
        return;
    }

    // InputActionから2軸の移動入力を取得
    const DirectX::XMFLOAT2 moveInput = InputAction::GetVector2(MOVE);

    // プレイヤーの回転行列を作る
    const Matrix rotationMatrix =
        Matrix::CreateFromQuaternion(transform->GetLocalRotation());

    // プレイヤーの正面方向
    Vector3 forward =
        Vector3::TransformNormal(
            Vector3::UnitZ,
            rotationMatrix
        );

    // プレイヤーの右方向
    Vector3 right =
        Vector3::TransformNormal(
            Vector3::UnitX,
            rotationMatrix
        );

    // 見上げ・見下ろしをしても地面と平行に移動する
    forward.y = 0.0f;
    right.y = 0.0f;
    if (forward.LengthSquared() > 0.0f)
    {
        forward.Normalize();
    }
    if (right.LengthSquared() > 0.0f)
    {
        right.Normalize();
    }

    Vector3 moveDirection = right * moveInput.x + forward * moveInput.y;

    // 斜め移動が速くならないように正規化
    if (moveDirection.LengthSquared() > 1.0f)
    {
        moveDirection.Normalize();
    }

    if (moveDirection.LengthSquared() <= 0.0f)
    {
        return;
    }

    const Vector3 nextPosition =
        transform->GetLocalPosition() +
        moveDirection * moveSpeed * deltaTime;

    transform->SetLocalPosition(nextPosition);
}

void PlayerMover::DebugComponent()
{
	ImGui::DragFloat("MoveSpeed", &moveSpeed, 0.1f, 0.0f, 100.0f);
}


nlohmann::json PlayerMover::SaveComponent()
{
    nlohmann::json compJson;
    compJson["Type"] = componentName;
    compJson["MoveSpeed"] = moveSpeed;
  
    return compJson;
}

void PlayerMover::LoadComponent(const nlohmann::json& compJson)
{
    moveSpeed = compJson.value("MoveSpeed", moveSpeed);
   
}
