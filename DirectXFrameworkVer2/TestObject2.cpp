#include "TestObject2.h"
#include "MeshRenderer.h"
#include "TestComponent.h"
#include "Transform.h"
#include "SpriteRenderer.h"
TestObject2::TestObject2()
{
	layer = Layer::DEFAULT;
	gameObjName = "TestObject2";
	AddComponent<Transform>(0);

	AddComponent<MeshRenderer>(1);
	AddComponent<TestComponent>(1);
	AddComponent<SpriteRenderer>(1, "assets/Image/man.png");

	//MeshRenderer* mesh = new MeshRenderer(this, 1);
}
