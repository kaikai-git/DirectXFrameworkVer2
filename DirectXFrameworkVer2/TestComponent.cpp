#include "TestComponent.h"
#include "TestObject.h"
#include "SceneManager.h"
TestComponent::TestComponent(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
	
	//SceneManager::GetInstance().GetCurrentScene()->AddObject(GameObject::Instantiate<TestObject>());
}