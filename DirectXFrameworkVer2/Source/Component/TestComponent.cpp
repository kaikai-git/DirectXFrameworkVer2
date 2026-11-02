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
		SceneManager::GetInstance().RequestChangeScene(SceneName::DebugScene);
	}

	if (DebugInput::GetKeyTrigger(VK_B))
	{
		SceneManager::GetInstance().RequestChangeScene(SceneName::Alpha);
	}*/

	/*if (DebugInput::GetKeyTrigger(VK_B))
	{
		mOwner->Destroy();
	}*/

}
