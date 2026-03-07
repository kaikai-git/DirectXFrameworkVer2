#include "TestScene.h"
#include "TestObject.h"
#include "Camera.h"
#include "Camera2.h"
#include "TestObject2.h"

void TestScene::Init()
{
	GameObject::Instantiate<TestObject>();
	//GameObject::Instantiate<TestObject2>();

	
	GameObject::Instantiate<Camera>();
	GameObject::Instantiate<Camera2>();

}

