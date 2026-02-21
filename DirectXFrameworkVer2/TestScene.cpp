#include "TestScene.h"
#include "TestObject.h"
#include "Camera.h"

void TestScene::Init()
{
	Instantiate(GameObject::Instantiate<TestObject>());
	Instantiate(GameObject::Instantiate<Camera>());


	//TestObject obj;
	//TestObject* t = new TestObject();
	//AddObject(std::make_unique<Camera>());
	//Camera* t = new Camera();

}

