#include "TestComponent.h"
#include "TestObject.h"
#include "DebugInput.h"
#include "SceneManager.h"
TestComponent::TestComponent(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
	
}

void TestComponent::UpdateRuntime(float deltaTime)
{
	/*if (DebugInput::GetKeyTrigger(VK_V))
	{
		SceneManager::GetInstance().RequestChangeScene(DEBUG_SCENE);
	}

	if (DebugInput::GetKeyTrigger(VK_B))
	{
		SceneManager::GetInstance().RequestChangeScene(ALPHA);
	}*/

	/*if (DebugInput::GetKeyTrigger(VK_B))
	{
		mOwner->Destroy();
	}*/

}
