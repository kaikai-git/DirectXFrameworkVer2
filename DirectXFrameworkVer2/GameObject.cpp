#include "GameObject.h"
#include "Component.h"

GameObject::GameObject()
{

}


void GameObject::RemoveComponent(std::unique_ptr<Component> component)
{
	auto iter = std::find(components.begin(), components.end(), component);
	if (iter != components.end())
	{
		components.erase(iter);
	}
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


void GameObject::Awake()
{
	if (!GetActive())return;
	AwakeComponents();
}


void GameObject::AwakeComponents()
{

	for (auto& comp : components)
	{
		comp->Awake();
	}
}

void GameObject::Start()
{
	if (!GetActive())return;
	isStarted = true;
	StartComponents();
}


void GameObject::StartComponents()
{

	for (auto& comp : components)
	{
		comp->Start();
	}
}

void GameObject::Update(float deltaTime)
{
	if (!GetActive())return;
	UpdateComponents(deltaTime);
}


void GameObject::UpdateComponents(float deltaTime)
{

	for (auto& comp : components)
	{
		comp->Update(deltaTime);
	}
}

void GameObject::Draw(Renderer* renderer)
{
	if (!GetActive())return;
	DrawComponents(renderer);
}


void GameObject::DrawComponents(Renderer* renderer)
{

	for (auto& comp : components)
	{
		comp->Draw(renderer);
	}
}

void GameObject::Destroy()
{
	isDead = true;
}
