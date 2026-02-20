#include "TestScene.h"
#include "TestObject.h"
void TestScene::Init()
{
	TestObject* testObject = new TestObject;
	AddObject(testObject);
}

void TestScene::Update(float deltaTime)
{
}

