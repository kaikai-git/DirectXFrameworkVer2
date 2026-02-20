#include "TestScene.h"
#include "TestObject.h"
#include "Camera.h"
void TestScene::Init()
{
	TestObject* testObject = new TestObject;
	AddObject(testObject);

	Camera* camera = new Camera;
	AddObject(camera);

	


}

void TestScene::Update(float deltaTime)
{
}

