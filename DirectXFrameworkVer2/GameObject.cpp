#include "GameObject.h"
#include "Component.h"

void GameObject::AddComponent(Component* component)
{
	int myOrder = component->GetUpdateOrder();
	auto iter = mComponents.begin();
	for (; iter != mComponents.end(); ++iter)
	{
		//©•ª‚æ‚è‘å‚«‚¢XV‡‚ª‚ ‚ê‚Îˆ—”²‚¯‚é
		if (myOrder < (*iter)->GetUpdateOrder())
		{
			break;
		}
	}

	mComponents.insert(iter, component);
}

void GameObject::RemoveComponent(Component* component)
{
	auto iter = std::find(mComponents.begin(), mComponents.end(), component);
	if (iter != mComponents.end())
	{
		mComponents.erase(iter);
	}
}

void GameObject::Instantiate()
{
}

bool GameObject::GetActive() const
{
	if (!mSelfActive)
	{
		return false;

	}

	if (mParent)
	{

		return mParent->GetActive();

	}

	return true;
}
