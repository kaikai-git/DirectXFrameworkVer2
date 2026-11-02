#include "Camera.h"
#include "CameraComponent.h"
#include "Transform.h"
#include <memory>
Camera::Camera()
{
	mGameObjName = "Camera";
	Transform* t = GetComponent<Transform>();
	t->SetLocalPosition(0,0,-10);
	AddComponent<CameraComponent>(1);

}

