#include "TestObject.h"
#include "MeshRenderer.h"
#include "TestComponent.h"
#include "Transform.h"
#include "SpriteRenderer.h"
TestObject::TestObject()
{
	layer = Layer::GAME_OBJECT;

	gameObjName = "TestObject";
	AddComponent<Transform>(0);

	AddComponent<MeshRenderer>(1);
	AddComponent<TestComponent>(1);
	AddComponent<SpriteRenderer>(1, "assets/Image/woman.png");

	//MeshRenderer* mesh = new MeshRenderer(this, 1);
}
