#include "DoorBehaviour.h"
#include "GameObject.h"
DoorBehaviour::DoorBehaviour(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{

}

void DoorBehaviour::Start()
{
	mTransform = mOwner->GetComponent<Transform>();
}


void DoorBehaviour::OnInteracted()
{
	
	currentOpenAngle = std::clamp(0.0f, MAX_OPEN_ANGLE, currentOpenAngle);

	mTransform->SetWorldRotation(0.0f,0.0f, currentOpenAngle);

}
