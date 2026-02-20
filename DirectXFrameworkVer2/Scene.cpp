#include "Scene.h"
#include "Renderer.h"

void Scene::Instantiate(GameObject* gameObject)
{
}

void Scene::Destroy(GameObject* gameobject)
{

}

void Scene::Init()
{

}
void Scene::Update(float deltaTime)
{


}

void Scene::Draw(Renderer* renderer)
{

	for (auto& o : sceneGameObjects)
	{
		o->Draw(renderer);
	}
}