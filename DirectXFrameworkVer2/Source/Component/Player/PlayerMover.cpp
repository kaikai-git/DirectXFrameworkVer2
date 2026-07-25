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
	if (!transform)
	{
		return;
	}

    if (transform == nullptr)
    {
        return;
    }

    // InputActionから2軸の移動入力を取得
    const DirectX::XMFLOAT2 moveInput = InputAction::GetVector2(MOVE);

    Vector3 moveDirection =
    {
        moveInput.x,
        0.0f,
        moveInput.y
    };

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
	ImGui::DragFloat("Move Speed", &moveSpeed, 0.1f, 0.0f, 100.0f);
}
