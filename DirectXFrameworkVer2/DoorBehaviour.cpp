#include "DoorBehaviour.h"
#include "GameObject.h"
DoorBehaviour::DoorBehaviour(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
	RegisterGameObjectProperty("HingeObject", "HingeObject", mHingeObject);

}

void DoorBehaviour::Start()
{
	mTransform = mOwner->GetComponent<Transform>();
}


void DoorBehaviour::OnInteractStart(GameObject* interactor)
{
	mInteractorTransform = interactor->GetComponent<Transform>();

	Vector3 hingePosition = mHingeObject.Get()->GetComponent<Transform>()->GetWorldPosition();

	Vector3 direction = mInteractorTransform->GetWorldPosition() - hingePosition;

	// 高さ方向は無視
	direction.y = 0.0f;

	direction.Normalize();

	// 掴んだ瞬間の情報を保存
	mGrabStartDirection = direction;
	mGrabStartOpenAngle = currentOpenAngle;

	mIsInteracting = true;
}


void DoorBehaviour::OnInteracting(GameObject* interactor)
{
	Vector3 hingePosition = mTransform->GetWorldPosition();

	currentOpenAngle = std::clamp(currentOpenAngle, 0.0f, MAX_OPEN_ANGLE);

	auto currentDirection = mInteractorTransform->GetWorldPosition() - hingePosition;

	currentDirection.y = 0.0f;
	currentDirection.Normalize();

	const float dot = std::clamp(mGrabStartDirection.Dot(currentDirection),-1.0f,1.0f);

	Vector3 cross = mGrabStartDirection.Cross(currentDirection);

	const float deltaAngle = DirectX::XMConvertToDegrees(std::atan2(cross.y, dot));

	currentOpenAngle = mGrabStartOpenAngle + deltaAngle;

	currentOpenAngle = std::clamp(currentOpenAngle,0.0f,MAX_OPEN_ANGLE);

	mTransform->SetWorldRotation(0.0f,currentOpenAngle,0.0f);
}

void DoorBehaviour::OnInteractEnd(GameObject* interactor)
{
	mIsInteracting = false;
	mInteractorTransform = nullptr;
}
