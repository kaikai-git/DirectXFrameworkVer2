#include "Camera2.h"
#include "CameraComponent.h"
#include "Transform.h"
#include <memory>
Camera2::Camera2()
{
	mGameObjName = "Camera2";
	//CameraComponent* cameraComponent = new CameraComponent(this, 1);
	AddComponent<CameraComponent>(1);
	Transform* t = GetComponent<Transform>();
	t->SetLocalPosition(0, 0, -10);

	//CameraComponent* t = new CameraComponent(this,1);

}
