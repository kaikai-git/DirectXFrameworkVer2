#include "Camera.h"
#include "CameraComponent.h"
Camera::Camera()
{
	gameObjName = "Camera";
	CameraComponent* cameraComponent = new CameraComponent(this, 1);


}

