#include "GameObjectReference.h"
#include "SceneManager.h"

void GameObjectReference::Set(GameObject* gameObject)
{
	if (!gameObject)
	{
		Clear();
		return;
	}
	mObject = gameObject;
	mUUID = gameObject->GetUUID();
}


bool GameObjectReference::Resolve()
{
	if (mUUID.empty())
	{
		mObject = nullptr;
		return false;
	}

	Scene* currentScene = SceneManager::GetInstance().GetCurrentScene();
	if (!currentScene)
	{
		mObject = nullptr;
		return false;
	}

	mObject = currentScene->FindGameObjectByUUID(mUUID);
	return mObject != nullptr;
}

void GameObjectReference::SetUUID(const std::string& uuid)
{
	mUUID = uuid;
	mObject = nullptr;
}

void GameObjectReference::Clear()
{
	mUUID.clear();
	mObject = nullptr;
}
