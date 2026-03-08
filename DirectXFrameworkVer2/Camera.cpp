#include "Camera.h"
#include "CameraComponent.h"
#include "Transform.h"
#include <memory>
Camera::Camera()
{
	gameObjName = "Camera";
	Transform* t = AddComponent<Transform>(0);
	t->SetLocalPosition(0,0,-10);
	AddComponent<CameraComponent>(1);

}

