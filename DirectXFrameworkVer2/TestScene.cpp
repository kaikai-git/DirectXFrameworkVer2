#include "TestScene.h"
#include "TestObject.h"
#include "Camera.h"

void TestScene::Init()
{
	GameObject::Instantiate<TestObject>();
	GameObject::Instantiate<Camera>();
}

