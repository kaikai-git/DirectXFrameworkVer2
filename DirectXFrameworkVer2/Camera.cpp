#include "Camera.h"
#include "CameraComponent.h"
#include "Transform.h"
#include <memory>
Camera::Camera()
{
	gameObjName = "Camera";
	//CameraComponent* cameraComponent = new CameraComponent(this, 1);
	Transform* t = AddComponent<Transform>(0);
	t->SetLocalPosition(0,0,-10);
	AddComponent<CameraComponent>(1);
	//CameraComponent* t = new CameraComponent(this,1);

}

