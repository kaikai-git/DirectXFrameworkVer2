#include "GameObject.h"
#include "Component.h"

void GameObject::AddComponent(Component* component)
{
	int myOrder = component->GetUpdateOrder();
	auto iter = components.begin();
	for (; iter != components.end(); ++iter)
	{
		//©•ª‚æ‚è‘å‚«‚¢XV‡‚ª‚ ‚ê‚Îˆ—”²‚¯‚é
		if (myOrder < (*iter)->GetUpdateOrder())
		{
			break;
		}
	}

	components.insert(iter, component);
}

void GameObject::RemoveComponent(Component* component)
{
	auto iter = std::find(components.begin(), components.end(), component);
	if (iter != components.end())
	{
		components.erase(iter);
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

void GameObject::Draw(Renderer* renderer)
{
	if (!GetActive())return;
	DrawComponents(renderer);
}


void GameObject::DrawComponents(Renderer* renderer)
{

	for (auto comp : components)
	{
		comp->Draw(renderer);
	}
}