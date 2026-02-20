#include "Camera.h"
#include "CameraComponent.h"
#include <memory>
Camera::Camera()
{
	gameObjName = "Camera";
	//CameraComponent* cameraComponent = new CameraComponent(this, 1);
	AddComponent<CameraComponent>(1);
	//CameraComponent* t = new CameraComponent(this,1);

}

