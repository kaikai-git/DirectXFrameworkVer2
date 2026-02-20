#include "Scene.h"
#include "Renderer.h"


void Scene::Init()
{

}

Scene::Scene()
{
}

Scene::~Scene()
{
	
}
void Scene::Instantiate(GameObject* gameObject)
{
}

void Scene::Destroy(GameObject* gameobject)
{

}

void Scene::Update(float deltaTime)
{
	for (auto& o : sceneGameObjects)
	{
		o->Update(deltaTime);
	}

}

void Scene::Draw(Renderer* renderer)
{

	for (auto& o : sceneGameObjects)
	{
		o->Draw(renderer);
	}
}