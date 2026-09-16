#include "Scene.h"
#include "Renderer.h"
#include "GameObject.h"
#include <nlohmann/json.hpp>
#include <fstream>
#include <iomanip>
#include "WindowManager.h"
#include "TestObject.h"
#include "DebugDraw.h"
#include "Debugger.h"
void Scene::Init(std::vector<WindowManager*>& windows)
{
	LoadSceneObj();					//オブジェクト自体のロード
	AddPendingObjToSceneObj();		//カメラをシーンゲームオブジェクトに追加してウィンドウとバインドする
	BindCameraWindow(windows);
}

Scene::Scene()
{
}

Scene::~Scene()
{
	//SaveSceneObj();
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


/**
 * @brief UUIDからゲームオブジェクト取得todo処理負荷対象
 *
 * @param label
 * @return 
 */
GameObject* Scene::FindGameObjectByUUID(const std::string& uuid)
{
	for (auto& object : sceneGameObjects)
	{
		if (!object->GetIsDestroy() && object->GetUUID() == uuid)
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
void Scene::DrawWorld(Renderer* renderer)
{
	//現在のオブジェクトをレイヤーごとに分ける
	SeparateLayer();

	//通常3Dオブジェクトを先に描画
	for (auto& targetLayer : layerGameObjects)
	{
		//UIレイヤーは後で描画するためスキップ
		if (targetLayer.first == Layer::UI)
		{
			continue;
		}

		for (auto& layerGameObject : targetLayer.second)
		{
			layerGameObject->Draw(renderer);
		}
	}

	
	
}

void Scene::DrawShadow(ShadowRenderer& shadowRenderer)
{
	// Shadowはカメラ外の敵も対象にするため、カメラ用のレイヤー分離結果を利用しない。
	for (const auto& gameObject : sceneGameObjects)
	{
		if (!gameObject ||
			gameObject->GetIsDestroy() ||
			gameObject->GetSpace() != GameObjectSpace::World)
		{
			continue;
		}

		gameObject->DrawShadow(shadowRenderer);
	}
}


/**
 * @brief デバッグ描画
 *
 * @param renderer
 */
void Scene::DrawDebug(Renderer* renderer)
{
	if (Debugger::GetInstance().isDebug)
	{
		//全3Dオブジェクトの後からデバッグ形状を重ねる
		for (auto& targetLayer : layerGameObjects)
		{
			for (auto& layerGameObject : targetLayer.second)
			{
				layerGameObject->DrawDebugComponents(renderer);
			}
		}
	}
}

/**
 * @brief UI描画レイヤーでわけるのは良くないかも
 *
 * @param renderer
 */
void Scene::DrawUI(Renderer* renderer)
{
	SeparateLayer();

	const auto uiLayer = layerGameObjects.find(Layer::UI);
	if (uiLayer == layerGameObjects.end())
	{
		return;
	}

	for (GameObject* gameObject : uiLayer->second)
	{
		gameObject->DrawUIComponents(renderer);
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

void Scene::SaveSceneObj()
{
	nlohmann::json sceneJson;

	for (auto& obj : sceneGameObjects)
	{
		// 各オブジェクトにJSONを作らせて、配列に追加
		sceneJson["Objects"].push_back(obj->SaveGameObject());
	}

	std::ofstream file(sceneJsonPath);
	if (file.is_open())
	{
		file << std::setw(4) << sceneJson << std::endl;
		std::cout << "Scene saved to " << sceneJsonPath << std::endl;
	}
}

/// <summary>
/// JSONから保存したゲームオブジェクト情報を読み出し
/// </summary>
void Scene::LoadSceneObj()
{
	std::ifstream file(sceneJsonPath);

	if (!file.is_open())return;

	nlohmann::json sceneJson;
	file >> sceneJson;
	//todoすべてのオブジェクトをロードしてからコンポーネントのロードを
	if (sceneJson.contains("Objects") && sceneJson["Objects"].is_array())
	{
		for (const auto& objData : sceneJson["Objects"]) 
		{
			std::string name = objData.value("Name", "NewObject");

			//Spaceを持たない既存データはUIレイヤーから判定する。
			int defaultSpace = static_cast<int>(GameObjectSpace::World);

			//JSONからLayerを取得 "Layer" が存在しない場合は、Layer::GAME_OBJECTを使用
			const int savedLayer = objData.value("Layer", static_cast<int>(Layer::GAME_OBJECT));

			//れいやーがUIの場合はSpaceをUIに設定
			if (savedLayer == static_cast<int>(Layer::UI))
			{
				defaultSpace = static_cast<int>(GameObjectSpace::UI);
			}

			const int savedSpace = objData.value("Space", defaultSpace);
			GameObjectSpace space = GameObjectSpace::World;
			if (savedSpace == static_cast<int>(GameObjectSpace::UI))
			{
				space = GameObjectSpace::UI;
			}

			GameObject* newObj = GameObject::Instantiate(name, space);

			newObj->LoadGameObject(objData);
		}
	}
}

//ウィンドウとシーンのカメラを紐づける
std::vector<CameraComponent*> Scene::BindCameraWindow(std::vector<WindowManager*>& windows)
{
	camComps.clear();

	for (const auto& obj: sceneGameObjects)
	{
		auto camComp = obj->GetComponent<CameraComponent>();
		if (camComp)
		{
			//カメラコンポーネントがついていれば
			camComps.push_back(camComp);
		}
	}

	//ウィンドウの数だけカメラコンポーネントがなければ新しく生成
	for (size_t i = 0; i < windows.size(); ++i) 
	{
		if (i < camComps.size()) 
		{
			// 既存のカメラを割り当て
			windows[i]->SetTargetCamera(camComps[i]);
		}
		else 
		{
			//カメラが足りない場合は新しく生成して割り当て
			GameObject* camObj = GameObject::Instantiate("Camera" + std::to_string(i));
			auto* newCam = camObj->AddComponent<CameraComponent>();
			windows[i]->SetTargetCamera(newCam);
		}
	}

	return camComps;
}
