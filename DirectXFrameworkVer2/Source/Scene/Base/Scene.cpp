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
#include "Prefab/PrefabManager.h"
#include "Transform.h"
#include <atomic>
#include <set>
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

/** @brief Sceneアドレスが再利用されても旧編集予約を識別できる世代を発行する */
Scene::Scene()
{
    static std::atomic<std::uint64_t> sequence{0};
    mSceneId = ++sequence;
}

Scene::~Scene()
{
	//SaveSceneObj();
}
/**
 * @brief Sceneの所有権を先に設定し、構築中だけAwakeを全Object生成後へ保留する
 * @param instantiateGameObj Sceneへ移すObject
 */
void Scene::Instantiate(std::unique_ptr<GameObject> instantiateGameObj)
{
	instantiateGameObj->mScene = this;
    instantiateGameObj->SetDeferredLifecycle(IsBuilding());
    if (!IsBuilding()) instantiateGameObj->Awake();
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
	AddPendingObjToSceneObj();
    for (const auto& id : mDestroyedPrefabInstances) prefabInstances.erase(id);
    mDestroyedPrefabInstances.clear();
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
 * @brief 追加待ちも含む生存ObjectをUUIDから解決する
 * @param uuid 検索するScene UUID
 * @return 一致するObject。存在しない場合はnullptr
 */
GameObject* Scene::FindGameObjectByUUID(const std::string& uuid)
{
	for (auto* object : GetAllGameObjects())
	{
		if (!object->GetIsDestroy() && object->GetUUID() == uuid)
		{
			return object;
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
	const nlohmann::json sceneJson = SerializeSceneFile();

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
    return SerializeSceneFile();
}

/**
 * @brief SceneVersion2として通常ObjectとPrefab接続情報を重複なく保存する
 * @return ディスクSceneデータ
 */
nlohmann::json Scene::SerializeSceneFile()
{
    AddPendingObjToSceneObj();
    Destroy();
    nlohmann::json data = { {"SceneVersion", 2}, {"Objects", nlohmann::json::array()}, {"PrefabInstances", nlohmann::json::array()} };
    for (auto& object : sceneGameObjects)
        if (!object->IsPrefabInstance()) data["Objects"].push_back(object->SaveGameObject());
    for (const auto& [id, record] : prefabInstances)
        if (!record.runtimeCreated) data["PrefabInstances"].push_back(record.Serialize());
    return data;
}

/**
 * @brief Play開始時の実体と全RecordをAssetに依存しない完全データで保存する
 * @return 完全Snapshot
 */
nlohmann::json Scene::SerializePlaySnapshot()
{
    AddPendingObjToSceneObj();
    Destroy();
    nlohmann::json data = { {"SceneVersion", 2}, {"PlaySnapshot", true}, {"Objects", nlohmann::json::array()}, {"PrefabInstances", nlohmann::json::array()} };
    for (auto& object : sceneGameObjects) data["Objects"].push_back(object->SaveGameObject());
    for (const auto& [id, record] : prefabInstances) data["PrefabInstances"].push_back(record.Serialize());
    return data;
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
 * @brief Prefab Recordを展開し、全Component・Hierarchy・参照の復元後にAwakeを解禁する
 * @param sceneJson シーン保存形式のJSON
 */
void Scene::LoadSceneFromJson(const nlohmann::json& sceneJson)
{
    std::vector<nlohmann::json> data;
    if (sceneJson.contains("Objects") && sceneJson["Objects"].is_array())
        for (const auto& object : sceneJson["Objects"]) data.push_back(object);
    if (sceneJson.contains("PrefabInstances"))
    {
        for (const auto& saved : sceneJson["PrefabInstances"])
        {
            auto record = PrefabInstanceRecord::Deserialize(saved);
            if (!sceneJson.value("PlaySnapshot", false))
            {
                const auto result = PrefabManager::GetInstance().ExpandRecord(record, data);
                if (!result) std::cerr << result.errorType << ": " << result.message << std::endl;
            }
            prefabInstances.insert_or_assign(record.instanceId, std::move(record));
        }
    }
    BeginBuild();
    try
    {
        std::vector<GameObject*> targets;
        for (const auto& object : data)
        {
            const int savedLayer = object.value("Layer", static_cast<int>(Layer::GAME_OBJECT));
            const int defaultSpace = savedLayer == static_cast<int>(Layer::UI) ? 1 : 0;
            const auto space = static_cast<GameObjectSpace>(object.value("Space", defaultSpace));
            auto owned = std::make_unique<GameObject>(space);
            GameObject* target = owned.get();
            target->SetDeferredLifecycle(true);
            target->PrepareDeserialize(object);
            Instantiate(std::move(owned));
            targets.push_back(target);
        }
        // 全Componentを生成してから値をロードし、参照の復元をObject順から独立させる。
        for (std::size_t index = 0; index < targets.size(); ++index) targets[index]->FinishDeserialize(data[index]);
        EndBuild();
    }
    catch (...)
    {
        // EndBuild後のAwakeが例外を送出した場合は、終了済みの深さを減らして巻き戻さない。
        if (mBuildDepth != 0) --mBuildDepth;
        throw;
    }
}

/** @brief 入れ子のPrefab構築でも最外側までLifecycleを保留する */
void Scene::BeginBuild()
{
    ++mBuildDepth;
}

/**
 * @brief 非Activeも含むHierarchyと派生値を復元してからAwakeを開始する
 * @param source ロードの更新元
 */
void Scene::EndBuild(PropertyUpdateSource source)
{
    if (mBuildDepth == 0 || --mBuildDepth != 0) return;
    AddPendingObjToSceneObj();
    for (auto* object : GetAllGameObjects())
        if (object->IsDeferredLifecycle() && object->GetTransform()) object->GetTransform()->ResolveParent();
    const auto objects = GetAllGameObjects();
    for (auto* object : objects)
    {
        if (!object->IsDeferredLifecycle()) continue;
        for (const auto& component : object->components)
        {
            std::vector<std::string> keys;
            for (const auto& property : component->GetProperties().GetProperties())
                if (!property.key.empty() && HasFlag(property.flags, PropertyFlags::Serialize)) keys.push_back(property.key);
            component->OnPropertiesApplied(keys, source);
        }
        object->SetDeferredLifecycle(false);
    }
    // 全対象の構築を先に完了させ、Awakeから別Objectを参照しても未構築状態を見せない。
    for (auto* object : objects) object->Awake();
}

/**
 * @brief 保存されたRoot IDでRuntime親変更後もRootを認識する
 * @param object 対象Object
 * @return 接続中InstanceのRootならtrue
 */
bool Scene::IsPrefabRoot(const GameObject& object) const
{
    const auto found = prefabInstances.find(object.GetPrefabInstanceId());
    return found != prefabInstances.end() && found->second.rootObjectId == object.GetPrefabObjectId();
}

/**
 * @brief Instance所属で全対象を先に固定し個別破棄へ渡す
 * @param instanceId 対象Instance
 */
void Scene::DestroyPrefabInstance(const std::string& instanceId)
{
    std::vector<GameObject*> targets;
    for (auto* object : GetAllGameObjects())
        if (object->GetPrefabInstanceId() == instanceId) targets.push_back(object);
    for (auto* object : targets) object->MarkDestroyed();
    mDestroyedPrefabInstances.push_back(instanceId);
}

/**
 * @brief 追加予約中のObjectもUUID解決とInstance破棄の対象へ含める
 * @return 所有Objectへの非所有参照
 */
std::vector<GameObject*> Scene::GetAllGameObjects() const
{
    std::vector<GameObject*> result;
    for (const auto& object : sceneGameObjects) result.push_back(object.get());
    for (const auto& object : pendingSceneGameObjects) result.push_back(object.get());
    return result;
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

    std::set<CameraComponent*> assigned;
    // Sparse Sceneでは通常ObjectとPrefabの並びが変わるため、用途を優先してカメラを割り当てる。
	for (size_t i = 0; i < windows.size(); ++i)
	{
        const bool sceneView = windows[i]->GetWindowType() == WindowType::Scene;
		CameraComponent* targetCamera = nullptr;
        for (auto* candidate : camComps)
        {
            if (assigned.contains(candidate)) continue;
            const bool editorCamera = candidate->GetOwner()->GetComponent<SceneCameraController>() != nullptr &&
                !candidate->GetOwner()->IsPrefabInstance();
            if (editorCamera == sceneView) { targetCamera = candidate; break; }
        }
        if (!targetCamera)
            for (auto* candidate : camComps)
                if (!assigned.contains(candidate)) { targetCamera = candidate; break; }
        if (!targetCamera)
        {
            // カメラが足りない場合は、Prefabから独立した通常Objectを追加する。
            GameObject* camObj = GameObject::Instantiate("Camera" + std::to_string(i));
            targetCamera = camObj->AddComponent<CameraComponent>();
        }

        // SceneViewの補助ComponentがPrefabの固定構造へ混入しないよう、操作用Cameraを通常Objectに分ける。
        if (sceneView && targetCamera->GetOwner()->IsPrefabInstance())
        {
            auto cameraObject = std::make_unique<GameObject>();
            auto* freeCamera = cameraObject->AddComponent<CameraComponent>();
            cameraObject->GetTransform()->SetLocalPosition(targetCamera->GetOwner()->GetTransform()->GetWorldPosition());
            cameraObject->GetTransform()->SetLocalRotation(targetCamera->GetOwner()->GetTransform()->GetWorldRotation());
            Instantiate(std::move(cameraObject));
            targetCamera = freeCamera;
        }
		windows[i]->SetTargetCamera(targetCamera);
        assigned.insert(targetCamera);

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
