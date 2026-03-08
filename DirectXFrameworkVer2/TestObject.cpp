#include "TestObject.h"
#include "MeshRenderer.h"
#include "TestComponent.h"
#include "Transform.h"
#include "AssetPath.h"

TestObject::TestObject()
{
	layer = Layer::A;

	gameObjName = "cylinder";
	AddComponent<Transform>(0);

	//AddComponent<MeshRenderer>(1);
	//AddComponent<TestComponent>(1);
	AddComponent<MeshRenderer>(1, "CylinderModel", "CylinderTex");

	//MeshRenderer* mesh = new MeshRenderer(this, 1);
}
