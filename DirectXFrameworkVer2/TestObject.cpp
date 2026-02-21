#include "TestObject.h"
#include "MeshRenderer.h"
#include "TestComponent.h"
#include "Transform.h"

TestObject::TestObject()
{
	gameObjName = "TestObject";
	AddComponent<Transform>(0);

	AddComponent<MeshRenderer>(1);
	AddComponent<TestComponent>(1);
	//MeshRenderer* mesh = new MeshRenderer(this, 1);
}
