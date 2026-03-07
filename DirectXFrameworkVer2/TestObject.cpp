#include "TestObject.h"
#include "MeshRenderer.h"
#include "TestComponent.h"
#include "Transform.h"
TestObject::TestObject()
{
	layer = Layer::GAME_OBJECT;

	gameObjName = "cylinder";
	AddComponent<Transform>(0);

	//AddComponent<MeshRenderer>(1);
	//AddComponent<TestComponent>(1);
	AddComponent<MeshRenderer>(1, "assets/Model/cylinder/cylinder.obj","assets/Model/cylinder");

	//MeshRenderer* mesh = new MeshRenderer(this, 1);
}
