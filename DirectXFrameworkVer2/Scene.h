#pragma once
#include "GameObject.h"
#include <vector>
#include <memory>
class Renderer;
class Scene
{
private:
	//ゲームオブジェクト配列
	std::vector<std::unique_ptr<GameObject>> sceneGameObjects;

public:
	Scene();
	~Scene();

	void Instantiate(GameObject* gameObject);	//生成
	void Destroy(GameObject* gameobject);

	virtual void Init();
	void Update(float deltaTime);
	void Draw(Renderer* renderer);
	void AddObject(std::unique_ptr<GameObject> obj) { sceneGameObjects.emplace_back(std::move(obj)); }

};

