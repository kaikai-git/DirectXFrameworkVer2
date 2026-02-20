#include "TestObject.h"
#include "MeshRenderer.h"

TestObject::TestObject()
{
	gameObjName = "TestObject";
	AddComponent<MeshRenderer>(1);
	//MeshRenderer* mesh = new MeshRenderer(this, 1);
}
