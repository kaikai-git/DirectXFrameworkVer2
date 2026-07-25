#include "PlayerMover.h"
#include "DebugInput.h"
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

	Vector3 moveDirection = Vector3::Zero;

	if (DebugInput::GetKeyPress(VK_W))
	{
		moveDirection.z += 1.0f;
	}
	if (DebugInput::GetKeyPress(VK_S))
	{
		moveDirection.z -= 1.0f;
	}
	if (DebugInput::GetKeyPress(VK_A))
	{
		moveDirection.x -= 1.0f;
	}
	if (DebugInput::GetKeyPress(VK_D))
	{
		moveDirection.x += 1.0f;
	}

	const DirectX::XMFLOAT2 leftStick = DebugInput::GetLeftAnalogStick();
	constexpr float stickDeadZone = 0.2f;
	if (std::abs(leftStick.x) >= stickDeadZone)
	{
		moveDirection.x += leftStick.x;
	}
	if (std::abs(leftStick.y) >= stickDeadZone)
	{
		moveDirection.z += leftStick.y;
	}

	if (moveDirection.LengthSquared() > 1.0f)
	{
		moveDirection.Normalize();
	}

	if (moveDirection != Vector3::Zero)
	{
		const Vector3 nextPosition =
			transform->GetLocalPosition() + moveDirection * moveSpeed * deltaTime;
		transform->SetLocalPosition(nextPosition);
	}
}

void PlayerMover::DebugComponent()
{
	ImGui::DragFloat("Move Speed", &moveSpeed, 0.1f, 0.0f, 100.0f);
}
