#include "TestObject.h"
#include "MeshRenderer.h"
#include "TestComponent.h"
#include "Transform.h"

TestObject::TestObject()
{
	mLayer = Layer::A;

	mGameObjName = "cylinder";

	//AddComponent<MeshRenderer>(1);
	//AddComponent<TestComponent>(1);
	AddComponent<MeshRenderer>(1, "Cylinder", "Cylinder");

	//MeshRenderer* mesh = new MeshRenderer(this, 1);
}
