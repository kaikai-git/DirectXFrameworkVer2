#include "TestObject2.h"
#include "MeshRenderer.h"
#include "TestComponent.h"
#include "Transform.h"
#include "SpriteRenderer.h"
TestObject2::TestObject2()
{
	mLayer = Layer::UI;
	mGameObjName = "boy";
	//AddComponent<Transform>(0);

	//AddComponent<MeshRenderer>(1);
	AddComponent<TestComponent>(1);
	AddComponent<SpriteRenderer>(1, "Boy");

	//MeshRenderer* mesh = new MeshRenderer(this, 1);
}
