#include "Scene.h"
#include "Renderer.h"
#include <iostream>
#include "GameObject.h"
#include <nlohmann/json.hpp>
#include <fstream>
#include <iomanip>
#include "WindowManager.h"
#include "CameraComponent.h"
#include "SceneCameraController.h"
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
	Attach(windows);
}

void Scene::Attach(std::vector<WindowManager*>& windows)
{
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
	if (!instantiateGameObj) return;
	mPendingSceneGameObjects.emplace_back(std::move(instantiateGameObj));	//保留リストに追加
}

//待機オブジェクトをシーンオブジェクトに移動
void Scene::AddPendingObjToSceneObj()
{
	if (mPendingSceneGameObjects.empty())return;

	for (std::unique_ptr<GameObject>& pendingObj : mPendingSceneGameObjects)
	{
		mSceneGameObjects.push_back(std::move(pendingObj));
	}

	mIsRequestSeparateLayer = true;

	mPendingSceneGameObjects.clear();
}

/**
 * @brief 破棄対象のEditor選択を解除してからシーンオブジェクトを削除する
 */
void Scene::Destroy()
{
	size_t beforeDestroySize = mSceneGameObjects.size();
	// Editorが保持する選択対象を破棄前に解除し、次のInspector描画で解放済み領域を読まない。
	for (const std::unique_ptr<GameObject>& obj : mSceneGameObjects)
	{
		//今から削除するGameObjectが選択中なら、選択解除しておく
		if (obj->IsDestroyed())
		{
			Debugger::GetInstance().ClearSelectionIfMatches(obj.get());
		}
	}

	mSceneGameObjects.erase(
		std::remove_if(mSceneGameObjects.begin(), mSceneGameObjects.end(),
			[](const std::unique_ptr<GameObject>& obj)
			{
				return
					obj->IsDestroyed();
			}),
		mSceneGameObjects.end()
	);

	//破壊されたオブジェクトがあればレイヤー更新依頼
	if (beforeDestroySize != mSceneGameObjects.size())
	{
		mIsRequestSeparateLayer = true;
	}
}

GameObject* Scene::FindGameObject(std::string objName)
{
	for (std::unique_ptr<GameObject>& object : mSceneGameObjects)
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
	for (std::unique_ptr<GameObject>& object : mSceneGameObjects)
	{
		if (!object->IsDestroyed() && object->GetUUID() == uuid)
		{
			return  object.get();
		}
	}
	return nullptr;
}

GameObject* Scene::FindGameObjectWithTag(Tag tag)
{
	for (std::unique_ptr<GameObject>& object : mSceneGameObjects)
	{
		if (!object->IsDestroyed() && object->GetTag() == tag)
		{
			return object.get();
		}
	}
	return nullptr;
}

void Scene::StartRuntime()
{
	AddPendingObjToSceneObj();

	// 親子関係は各オブジェクトのTransform::StartRuntimeで復元されるため、そのまま順に開始すると、
	// 子より前に保存された親のStartRuntimeでは子がまだ見つからない（PlayerDetectorが子のカメラを探せず、アイテムを取得できなくなる）。
	// EditからのPlayではStartEditorで復元済みなので、タイトルやロード画面から直接開始する場合も、開始前に同じ状態へそろえる。
	for (std::unique_ptr<GameObject>& object : mSceneGameObjects)
	{
		// 開始済みのオブジェクトは親子関係も復元済みなので、毎フレームの呼び出しで検索し直さない。
		if (!object->IsRuntimeStarted())
		{
			object->ResolveSavedParent();
		}
	}

	// すべてのGameObjectを先に配置し、StartRuntime内の参照解決で生成順に依存しないようにする。
	for (std::unique_ptr<GameObject>& object : mSceneGameObjects)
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
	for (std::unique_ptr<GameObject>& object : mSceneGameObjects)
	{
		object->StartEditor();
	}
}

/**
 * @brief Edit中のシーンを更新する
 * @details
 * - 追加されたGameObjectを配置して、全GameObjectの編集用更新を行う
 * - 全GameObjectの編集用更新後にLateUpdateを行い、最後に破棄予定のGameObjectを解放する
 * @param deltaTime 前フレームからの経過秒数
 */
void Scene::UpdateEditor(float deltaTime)
{
	StartEditor();
	for (std::unique_ptr<GameObject>& object : mSceneGameObjects)
	{
		object->UpdateEditor(deltaTime);
	}

	for (std::unique_ptr<GameObject>& object : mSceneGameObjects)
	{
		object->LateUpdateEditor(deltaTime);
	}

	Destroy();
}

/**
 * @brief Play中のシーンを更新する
 * @details
 * - 追加されたGameObjectを配置して、全GameObjectの通常更新を行う
 * - 全GameObjectの通常更新後にLateUpdateを行い、最後に破棄予定のGameObjectを解放する
 */
void Scene::UpdateRuntime()
{
	StartRuntime();

	for (std::unique_ptr<GameObject>& object : mSceneGameObjects)
	{
		object->UpdateRuntime();
	}

	// 別のGameObjectの更新結果も使えるよう、通常更新を全員分終えてからLateUpdateする。
	for (std::unique_ptr<GameObject>& object : mSceneGameObjects)
	{
		object->LateUpdateRuntime();
	}

	// このフレームで破棄予定になったGameObjectは、LateUpdate中に状態を確認できるよう最後に解放する。
	Destroy();
}

/** @brief ポーズ中もUIを更新できるよう、配置済みのオブジェクトをゲーム側の開始処理なしで更新する */
void Scene::UpdateUnscaled()
{
	for (std::unique_ptr<GameObject>& object : mSceneGameObjects)
	{
		object->UpdateUnscaled();
	}
}

/**
 * @brief Pause中の編集をRuntime Sceneへ反映する
 * @details
 * - Pause中に追加されたGameObjectを配置して初期化する
 * - 全GameObjectを編集用に更新してから、経過時間0でLateUpdateする
 * - LateUpdateまで終えたら破棄予定のGameObjectを解放する
 * @param deltaTime シーンカメラの移動などの編集操作に使う経過秒数
 */
void Scene::UpdateEditorPaused(float deltaTime)
{
	AddPendingObjToSceneObj();
	for (std::unique_ptr<GameObject>& object : mSceneGameObjects)
	{
		object->StartRuntime();
	}

	for (std::unique_ptr<GameObject>& object : mSceneGameObjects)
	{
		object->UpdateEditor(deltaTime);
	}

	// 編集で変えた位置などは反映し、姿勢や補間を時間で進める処理には0秒を渡す。
	for (std::unique_ptr<GameObject>& object : mSceneGameObjects)
	{
		object->LateUpdateEditor(0.0f);
	}

	Destroy();
}

//todoレイヤー順に描画出来る仕組みも必要
void Scene::DrawWorld(Renderer* renderer)
{
	//現在のオブジェクトをレイヤーごとに分ける
	SeparateLayer();

	//通常3Dオブジェクトを先に描画
	for (std::pair<const Layer, std::vector<GameObject*>>& targetLayer : mLayerGameObjects)
	{
		//UIレイヤーは後で描画するためスキップ
		if (targetLayer.first == Layer::UI)
		{
			continue;
		}

		for (GameObject*& layerGameObject : targetLayer.second)
		{
			layerGameObject->Draw(renderer);
		}
	}

	
	
}

void Scene::DrawWorldUI(Renderer* renderer)
{
	// レイヤー分けは同じフレームのDrawWorldで済んでいるため、その結果を使う。
	for (std::pair<const Layer, std::vector<GameObject*>>& targetLayer : mLayerGameObjects)
	{
		// 画面座標で配置するUIレイヤーは、UI Passで描画する。
		if (targetLayer.first == Layer::UI)
		{
			continue;
		}

		for (GameObject*& layerGameObject : targetLayer.second)
		{
			layerGameObject->DrawWorldUIComponents(renderer);
		}
	}
}

void Scene::DrawTransparent(Renderer* renderer)
{
	// 同じScene Pass内のDrawWorldで作った分類を使い、画面座標のUIは後続パスへ残す。
	for (std::pair<const Layer, std::vector<GameObject*>>& targetLayer : mLayerGameObjects)
	{
		if (targetLayer.first == Layer::UI) continue;
		for (GameObject* object : targetLayer.second) object->DrawTransparentComponents(renderer);
	}
}

void Scene::DrawShadow(ShadowRenderer& shadowRenderer)
{
	// Shadowはカメラ外の敵も対象にするため、カメラ用のレイヤー分離結果を利用しない。
	for (const std::unique_ptr<GameObject>& gameObject : mSceneGameObjects)
	{
		if (gameObject->IsDestroyed() || gameObject->GetSpace() != GameObjectSpace::World)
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
	if (Debugger::GetInstance().mIsDebug)
	{
		//全3Dオブジェクトの後からデバッグ形状を重ねる
		for (std::pair<const Layer, std::vector<GameObject*>>& targetLayer : mLayerGameObjects)
		{
			for (GameObject*& layerGameObject : targetLayer.second)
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

	const auto uiLayer = mLayerGameObjects.find(Layer::UI);
	if (uiLayer == mLayerGameObjects.end())
	{
		return;
	}

	// 親の直後に子孫を描く。
	auto drawSubtree = [renderer]<typename Self>(Self&& self, GameObject* object) -> void
	{
		// UI以外の枝や非アクティブな枝は子孫も描画対象にしない。
		if (object->GetLayer() != Layer::UI || !object->IsActive())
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
	if (!mIsRequestSeparateLayer)return;

	mLayerGameObjects.clear();

	for (std::unique_ptr<GameObject>& gameObject : mSceneGameObjects)
	{
		mLayerGameObjects[gameObject->GetLayer()].emplace_back(gameObject.get());
	}

	mIsRequestSeparateLayer = false;
}

std::vector<GameObject*> Scene::GetRawCurrentSceneGameObjects() const
{
	std::vector<GameObject*>rawGameObjects;
	rawGameObjects.reserve(mSceneGameObjects.size());
	for (const std::unique_ptr<GameObject>& gameObj : mSceneGameObjects)
	{
		rawGameObjects.push_back(gameObj.get());
	}
	return rawGameObjects;
}	//シーンのゲームオブジェクトを返す

void Scene::SaveSceneObj()
{
	const nlohmann::json sceneJson = SerializeScene();

	std::ofstream file(mSceneJsonPath);
	if (file.is_open())
	{
		file << std::setw(4) << sceneJson << std::endl;
		std::cout << "Scene saved to " << mSceneJsonPath << std::endl;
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
	for (std::unique_ptr<GameObject>& obj : mSceneGameObjects)
	{
		sceneJson["Objects"].push_back(obj->SaveGameObject());
	}
	return sceneJson;
}

/**
 * @brief mSceneJsonPathのファイルからシーンJSONを読み込む
 */
void Scene::LoadSceneFromFile()
{
	std::ifstream file(mSceneJsonPath);

	if (!file.is_open())return;

	nlohmann::json sceneJson;
	file >> sceneJson;
	LoadSceneFromJson(sceneJson);
}

/**
 * @brief JSONのGameObjectを既存のFactoryで生成してシーンの待機リストへ追加する
 * @param sceneJson シーン保存形式のJSON
 * @param beforeEachObject 各GameObjectの生成前に呼ぶ処理。falseを返すとそこで生成をやめる
 */
void Scene::LoadSceneFromJson(const nlohmann::json& sceneJson, const std::function<bool(size_t objectIndex)>& beforeEachObject)
{
	//todoすべてのオブジェクトをロードしてからコンポーネントのロードを
	if (sceneJson.contains("Objects") && sceneJson["Objects"].is_array())
	{
		const nlohmann::json& objects = sceneJson["Objects"];
		for (size_t objectIndex = 0; objectIndex < objects.size(); ++objectIndex)
		{
			// ワーカーで生成する場合は、ここで中断要求を確かめる。1個のGameObjectの生成は途中で止められないため、その手前で区切る。
			if (beforeEachObject && !beforeEachObject(objectIndex))
			{
				return;
			}
			LoadGameObjectFromJson(objects[objectIndex]);
		}
	}
}

GameObject* Scene::LoadGameObjectFromJson(const nlohmann::json& objData)
{
	//名前はLoadGameObjectがJSONから設定するため、ここでは空間区分だけを決める。

	//Spaceを持たない既存データはUIレイヤーから判定する。
	int defaultSpace = static_cast<int>(GameObjectSpace::World);

	//JSONからLayerを取得 "Layer" が存在しない場合は、Layer::GameObjectを使用
	const int savedLayer = objData.value("Layer", static_cast<int>(Layer::GameObject));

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

	// ロード中の現在のシーンはロード画面なので、ワーカーで生成中のシーンへ確実に追加されるよう、このシーンの待機リストへ直接入れる。
	auto gameObj = std::make_unique<GameObject>(space);
	GameObject* newObj = gameObj.get();
	Instantiate(std::move(gameObj));

	newObj->LoadGameObject(objData);
	return newObj;
}

/**
 * @details
 * - シーン内のCameraComponentを集める。割り当てるウィンドウが無ければ、カメラを補わずに終了する
 * - SceneCameraControllerを持たない最初のカメラをゲームカメラにする。無ければ新しく作る
 * - Debugビルドだけ、SceneCameraControllerを持つ最初のカメラをシーンカメラにする。
 *   無ければゲームカメラ以外の最初のカメラ、それも無ければ新しく作ったカメラにして、SceneCameraControllerを付ける
 * - すべてのウィンドウに、同じゲームカメラとシーンカメラを割り当てる
 */
std::vector<CameraComponent*> Scene::BindCameraWindow(std::vector<WindowManager*>& windows)
{
	mCamComps.clear();

	for (const std::unique_ptr<GameObject>& obj: mSceneGameObjects)
	{
		CameraComponent* camComp = obj->GetComponent<CameraComponent>();
		if (camComp)
		{
			//カメラコンポーネントがついていれば
			mCamComps.push_back(camComp);
		}
	}

	// 映すウィンドウが無いのにカメラを作ると、まだ現在のシーンになっていないシーンへ不要なGameObjectを増やしてしまう。
	// テストのようにウィンドウを渡さず配置だけを行う場合もあるため、カメラの補充はウィンドウがあるときに限る。
	if (windows.empty())
	{
		return mCamComps;
	}

	// 保存順でカメラを選ぶと、シーンカメラが先に保存されたシーンでPlay中にシーンカメラが映ってしまう。
	// プレイヤーの視点などのゲームカメラにはSceneCameraControllerが付かないため、その有無で見分ける。
	CameraComponent* gameCamera = nullptr;
	for (CameraComponent* camera : mCamComps)
	{
		if (!camera->GetOwner()->GetComponent<SceneCameraController>())
		{
			gameCamera = camera;
			break;
		}
	}
	if (!gameCamera)
	{
		GameObject* cameraObject = GameObject::Instantiate("Camera0");
		gameCamera = cameraObject->AddComponent<CameraComponent>();
	}

	CameraComponent* sceneCamera = nullptr;
#ifdef _DEBUG
	// シーンカメラはエディタの機能なので、Releaseビルドでは割り当てない。
	for (CameraComponent* camera : mCamComps)
	{
		if (camera->GetOwner()->GetComponent<SceneCameraController>())
		{
			sceneCamera = camera;
			break;
		}
	}
	// SceneCameraControllerを付けたカメラが無いシーンでも、ゲームカメラとは別のカメラがあればそれを使い、
	// 新しいGameObjectを増やさずにシーンカメラにする。
	if (!sceneCamera)
	{
		for (CameraComponent* camera : mCamComps)
		{
			if (camera != gameCamera)
			{
				sceneCamera = camera;
				break;
			}
		}
	}
	if (!sceneCamera)
	{
		GameObject* cameraObject = GameObject::Instantiate("SceneCamera");
		sceneCamera = cameraObject->AddComponent<CameraComponent>();
	}

	GameObject* sceneCameraObject = sceneCamera->GetOwner();
	if (!sceneCameraObject->GetComponent<SceneCameraController>())
	{
		sceneCameraObject->AddComponent<SceneCameraController>();
	}
#endif

	for (WindowManager* window : windows)
	{
		window->SetGameCamera(gameCamera);
		window->SetSceneCamera(sceneCamera);
	}

	return mCamComps;
}
