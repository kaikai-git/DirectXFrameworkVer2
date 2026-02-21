#include "TestObject.h"
#include "MeshRenderer.h"
#include "TestComponent.h"
TestObject::TestObject()
{
	gameObjName = "TestObject";
	AddComponent<MeshRenderer>(1);
	AddComponent<TestComponent>(1);

	//MeshRenderer* mesh = new MeshRenderer(this, 1);
}
