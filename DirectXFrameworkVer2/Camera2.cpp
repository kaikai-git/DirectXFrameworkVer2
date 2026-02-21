#include "Camera2.h"
#include "CameraComponent.h"
#include <memory>
Camera2::Camera2()
{
	gameObjName = "Camera2";
	//CameraComponent* cameraComponent = new CameraComponent(this, 1);
	AddComponent<CameraComponent>(1);
	//CameraComponent* t = new CameraComponent(this,1);

}