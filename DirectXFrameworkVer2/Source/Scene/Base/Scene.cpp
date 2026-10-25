#include "Scene.h"
#include "Renderer.h"
#include "GameObject.h"
#include <nlohmann/json.hpp>
#include <fstream>
#include <iomanip>
#include "WindowManager.h"
#include "CameraComponent.h"
#include "SceneCameraController.h"
#include "TestObject.h"
#include "DebugDraw.h"
#include "Debugger.h"
/**
 * @brief シーンをディスクまたはPlay開始前の保存状態から構築する
 * @param windows カメラを割り当てるウィンドウ
 * @param sceneSnapshot 指定時はディスクの代わりに復元するシーンデータ
 */
void Scene::Init(std::vector<WindowManager*>& windows, const nlohmann::json* sceneSnapshot)
{
	if (sceneSnapshot) LoadSceneFromJson(*sceneSnapshot);
	else LoadSceneFromFile();
	AddPendingObjToSceneObj();		//ロード中に生成したGameObjectをシーンへ配置する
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

	isRequestSeparateLayer = true;

	pendingSceneGameObjects.clear();
}

/**
 * @brief 破棄対象のEditor選択を解除してからシーンオブジェクトを削除する
 */
void Scene::Destroy()
{
	size_t beforeDestroySize = sceneGameObjects.size();
	// Editorが保持する選択対象を破棄前に解除し、次のInspector描画で解放済み領域を読まない。
	for (const auto& obj : sceneGameObjects)
	{
		//今から削除するGameObjectが選択中なら、選択解除しておく
		if (obj->GetIsDestroy())
		{
			Debugger::GetInstance().ClearSelectionIfMatches(obj.get());
		}
	}

	sceneGameObjects.erase(
		std::remove_if(sceneGameObjects.begin(), sceneGameObjects.end(),
			[](const std::unique_ptr<GameObject>& obj)
			{
				return
					obj->GetIsDestroy();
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

GameObject* Scene::FindGameObjectWithTag(Tag tag)
{
	for (auto& object : sceneGameObjects)
	{
		if (!object->GetIsDestroy() && object->GetTag() == tag)
		{
			return object.get();
		}
	}
	return nullptr;
}

void Scene::StartRuntime()
{
	AddPendingObjToSceneObj();
	// すべてのGameObjectを先に配置し、StartRuntime内の参照解決で生成順に依存しないようにする。
	for (auto& object : sceneGameObjects)
	{
		object->StartRuntime();
	}
}

/**
 * @brief 全GameObjectを配置してからEditor用の開始処理を呼ぶ
 * 親子参照などの解決が生成順に依存しないようにする。
 */
void Scene::StartEditor()
{
	AddPendingObjToSceneObj();
	for (auto& object : sceneGameObjects)
	{
		object->StartEditor();
	}
}

void Scene::UpdateEditor(float deltaTime)
{
	StartEditor();
	for (auto& object : sceneGameObjects)
	{
		object->UpdateEditor(deltaTime);
	}
	Destroy();
}

void Scene::UpdateRuntime(float deltaTime)
{
	// 未開始のオブジェクトをすべてシーンへ配置してから起動する。
	StartRuntime();

	//更新処理
	for (auto& o : sceneGameObjects)
	{
		o->UpdateRuntime(deltaTime);

	}

	//削除処理
	Destroy();
}

/**
 * @brief Pause中の編集をRuntime Sceneへ反映
 */
void Scene::UpdatePaused(float deltaTime)
{
	AddPendingObjToSceneObj();
	for (auto& object : sceneGameObjects)
	{
		// Pause中の新規生成だけをStartさせる
		object->StartRuntime();
		
	}

	
	for (auto& object : sceneGameObjects)
	{
		object->UpdateEditor(deltaTime);
	}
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

void Scene::DrawWorldUI(Renderer* renderer)
{
	// レイヤー分けは同じフレームのDrawWorldで済んでいるため、その結果を使う。
	for (auto& targetLayer : layerGameObjects)
	{
		// 画面座標で配置するUIレイヤーは、UI Passで描画する。
		if (targetLayer.first == Layer::UI)
		{
			continue;
		}

		for (auto& layerGameObject : targetLayer.second)
		{
			layerGameObject->DrawWorldUIComponents(renderer);
		}
	}
}

void Scene::DrawTransparent(Renderer* renderer)
{
	// 同じScene Pass内のDrawWorldで作った分類を使い、画面座標のUIは後続パスへ残す。
	for (auto& targetLayer : layerGameObjects)
	{
		if (targetLayer.first == Layer::UI) continue;
		for (auto* object : targetLayer.second) object->DrawTransparentComponents(renderer);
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
 * @brief UIレイヤーのルートから親子順に描画し、子を親より手前へ重ねる
 * @param renderer UI描画に使うRenderer
 */
void Scene::DrawUI(Renderer* renderer)
{
	SeparateLayer();

	const auto uiLayer = layerGameObjects.find(Layer::UI);
	if (uiLayer == layerGameObjects.end())
	{
		return;
	}

	// 親の直後に子孫を描く。
	auto drawSubtree = [renderer](auto&& self, GameObject* object) -> void
	{
		// UI以外の枝や非アクティブな枝は子孫も描画対象にしない。
		if (!object || object->GetLayer() != Layer::UI || !object->GetActive())
		{
			return;
		}
		object->DrawUIComponents(renderer);
		for (GameObject* child : object->GetChildren())
		{
			self(self, child);
		}
	};
	for (GameObject* gameObject : uiLayer->second)
	{
		// 子は親の再帰処理で描くため、シーン内の並び順からはルートだけを始点にする。
		if (gameObject->GetParent() == nullptr)
		{
			drawSubtree(drawSubtree, gameObject);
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

void Scene::SaveSceneObj()
{
	const nlohmann::json sceneJson = SerializeScene();

	std::ofstream file(sceneJsonPath);
	if (file.is_open())
	{
		file << std::setw(4) << sceneJson << std::endl;
		std::cout << "Scene saved to " << sceneJsonPath << std::endl;
	}
}

/**
 * @brief 編集状態を既存のシーン保存形式でメモリに記録する
 * @return シーン内のGameObjectを含むJSON
 */
nlohmann::json Scene::SerializeScene()
{
	AddPendingObjToSceneObj();
	Destroy();
	nlohmann::json sceneJson;
	for (auto& obj : sceneGameObjects)
	{
		sceneJson["Objects"].push_back(obj->SaveGameObject());
	}
	return sceneJson;
}

/**
 * @brief sceneJsonPathのファイルからシーンJSONを読み込む
 */
void Scene::LoadSceneFromFile()
{
	std::ifstream file(sceneJsonPath);

	if (!file.is_open())return;

	nlohmann::json sceneJson;
	file >> sceneJson;
	LoadSceneFromJson(sceneJson);
}

/**
 * @brief JSONのGameObjectを既存のFactoryで生成してシーンへ追加する
 * @param sceneJson シーン保存形式のJSON
 */
void Scene::LoadSceneFromJson(const nlohmann::json& sceneJson)
{
	//todoすべてのオブジェクトをロードしてからコンポーネントのロードを
	if (sceneJson.contains("Objects") && sceneJson["Objects"].is_array())
	{
		for (const auto& objData : sceneJson["Objects"]) 
		{
			LoadGameObjectFromJson(objData);
		}
	}
}

GameObject* Scene::LoadGameObjectFromJson(const nlohmann::json& objData)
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
	return newObj;
}

/**
 * @brief 各ウィンドウへカメラを割り当て、SceneView用の操作Componentを補う
 * @param windows カメラを割り当てるウィンドウ
 * @return シーンに元から存在したCameraComponentの一覧
 */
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
		CameraComponent* targetCamera = nullptr;
		if (i < camComps.size()) 
		{
			// 既存のカメラを割り当て
			targetCamera = camComps[i];
		}
		else 
		{
			//カメラが足りない場合は新しく生成して割り当て
			GameObject* camObj = GameObject::Instantiate("Camera" + std::to_string(i));
			targetCamera = camObj->AddComponent<CameraComponent>();
		}

		windows[i]->SetTargetCamera(targetCamera);

		//シーンビューの時はシーンカメラ用のコンポーネントを追加
		if (windows[i]->GetWindowType() == WindowType::Scene)
		{
			GameObject* cameraObject = targetCamera->GetOwner();
			if (!cameraObject->GetComponent<SceneCameraController>())
			{
				cameraObject->AddComponent<SceneCameraController>();
			}
		}
	}

	return camComps;
}
