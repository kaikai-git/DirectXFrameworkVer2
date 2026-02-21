#pragma once
#include "GameObject.h"
#include <vector>
#include <memory>
class Renderer;
class GameObject;
class Scene
{
private:
	//ゲームオブジェクト配列
	std::vector<std::unique_ptr<GameObject>> sceneGameObjects;					//シーン内のゲームオブジェクト
	std::vector<std::unique_ptr<GameObject>> pendingSceneGameObjects;			//シーン内の生成待機のゲームオブジェクトUpdateの最後に生成
	std::vector<std::unique_ptr<GameObject>> pendingDestroySceneGameObjects;	//シーン内の破壊待機のゲームオブジェクト予約生成の直前に破壊
	void AddPendingObjToSceneObj();		//待機オブジェクトをシーンオブジェクトに追加

public:
	Scene();
	~Scene();

	void Instantiate(std::unique_ptr<GameObject>);	//生成
	void Destroy();

	virtual void Init();
	void Update(float deltaTime);
	void Draw(Renderer* renderer);
	//void AddObject(std::unique_ptr<GameObject> obj) { sceneGameObjects.emplace_back(std::move(obj)); }
	std::vector<GameObject*>GetRawCurrentSceneGameObjects()const 
	{ 
		std::vector<GameObject*>rawGameObjects;
		rawGameObjects.reserve(sceneGameObjects.size());
		for (const auto& gameObj : sceneGameObjects)
		{
			rawGameObjects.push_back(gameObj.get());
		}
		return rawGameObjects;
	}	//シーンのゲームオブジェクトを返す
};

