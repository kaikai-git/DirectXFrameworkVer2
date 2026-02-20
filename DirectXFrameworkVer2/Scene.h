#pragma once
#include "GameObject.h"
#include <vector>
class Renderer;
class Scene
{
private:
	//ゲームオブジェクト配列
	std::vector<GameObject*> sceneGameObjects;
public:
	void Instantiate(GameObject* gameObject);	//生成
	void Destroy(GameObject* gameobject);

	virtual void Init();
	virtual void Update(float deltaTime);
	void Draw(Renderer* renderer);
	void AddObject(GameObject* obj) { sceneGameObjects.emplace_back(obj); }

};

