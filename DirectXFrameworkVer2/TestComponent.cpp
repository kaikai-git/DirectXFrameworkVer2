#include "TestComponent.h"
#include "TestObject.h"
#include "SceneManager.h"
#include "DebugInput.h"
TestComponent::TestComponent(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
	
}

void TestComponent::Update(float deltaTime)
{
	if (DebugInput::GetKeyTrigger(VK_A))
	{
		SceneManager::GetInstance().GetCurrentScene()->Instantiate(GameObject::Instantiate<TestObject>());
	}

	if (DebugInput::GetKeyTrigger(VK_B))
	{
		mOwner->Destroy();
	}

}