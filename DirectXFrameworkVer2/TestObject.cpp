#include "TestObject.h"
#include "MeshRenderer.h"

TestObject::TestObject()
{
	MeshRenderer* meshRenderer = new MeshRenderer(this, 1);
}
