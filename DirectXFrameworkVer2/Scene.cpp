#include "Scene.h"
#include "Renderer.h"
#include "GameObject.h"

void Scene::Init()
{

}

Scene::Scene()
{
}

Scene::~Scene()
{
	
}
void Scene::Instantiate(std::unique_ptr<GameObject> instantiateGameObj)
{
	instantiateGameObj->Awake();
	pendingSceneGameObjects.emplace_back(std::move(instantiateGameObj));	//保留リストに追加
}

//待機オブジェクトをシーンオブジェクトに移動
void Scene::AddPendingObjToSceneObj()
{
	if (pendingSceneGameObjects.empty())return;

	for (auto& pendingObj : pendingSceneGameObjects)
	{
		sceneGameObjects.push_back(std::move(pendingObj));
	}

	//Startを呼ぶ
	for (auto& o : sceneGameObjects) 
	{
		if (!o->GetIsStarted()) // 未開始なら
		{ 
			o->Start();         
		}
	}

	isRequestSeparateLayer = true;

	pendingSceneGameObjects.clear();
}

//破壊フラグの立ったシーンオブジェクトを削除
void Scene::Destroy()
{
	size_t beforeDestroySize = sceneGameObjects.size();

	sceneGameObjects.erase(
		std::remove_if(sceneGameObjects.begin(), sceneGameObjects.end(),
			[](const std::unique_ptr<GameObject>& obj)
			{
				return obj->GetIsDestroy();
			}),
		sceneGameObjects.end()
	);

	//破壊されたオブジェクトがあればレイヤー更新依頼
	if (beforeDestroySize != sceneGameObjects.size())
	{
		isRequestSeparateLayer = true;
	}
}

GameObject* Scene::FindGameObject(std::string objName)
{
	for (auto& object : sceneGameObjects)
	{
		if (object->GetName() == objName)
		{
			return  object.get();
		}
	}
	return nullptr;
}

void Scene::Update(float deltaTime)
{
	//オブジェクト追加処理
	AddPendingObjToSceneObj();

	//更新処理
	for (auto& o : sceneGameObjects)
	{
		o->Update(deltaTime);

	}

	//削除処理
	Destroy();
}

//todoレイヤー順に描画出来る仕組みも必要
void Scene::Draw(Renderer* renderer)
{
	//現在のオブジェクトをレイヤーごとに分ける
	SeparateLayer();

	//分けたレイヤーを順番に描画
	for (auto& targetLayer : layerGameObjects)
	{
		for (auto& layerGameObject : targetLayer.second)
		{
			layerGameObject->Draw(renderer);
		}
	}
}

void Scene::SeparateLayer()
{
	if (!isRequestSeparateLayer)return;

	layerGameObjects.clear();

	for (auto& gameObject : sceneGameObjects)
	{
		layerGameObjects[gameObject->GetLayer()].emplace_back(gameObject.get());
	}

	isRequestSeparateLayer = false;
}

std::vector<GameObject*> Scene::GetRawCurrentSceneGameObjects() const
{
	std::vector<GameObject*>rawGameObjects;
	rawGameObjects.reserve(sceneGameObjects.size());
	for (const auto& gameObj : sceneGameObjects)
	{
		rawGameObjects.push_back(gameObj.get());
	}
	return rawGameObjects;
}	//シーンのゲームオブジェクトを返す


