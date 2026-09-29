#pragma once
#include <vector>
#include <memory>
#include <string>
#include <map>
#include <nlohmann/json.hpp>
#include "Layer.h"
#include "Prefab/PrefabTypes.h"
#include "Component/Property/ComponentProperty.h"
#include <cstdint>
class Renderer;
class ShadowRenderer;
class GameObject;
class CameraComponent;
class WindowManager;
class Scene
{
private:
	std::uint64_t mSceneId = 0;
	unsigned int mBuildDepth = 0;
	std::vector<std::string> mDestroyedPrefabInstances;
	bool isRequestSeparateLayer = true;	//レイヤー分け依頼フラグ
	//ゲームオブジェクト配列
	std::vector<std::unique_ptr<GameObject>> sceneGameObjects;					//シーン内のゲームオブジェクト
	std::vector<std::unique_ptr<GameObject>> pendingSceneGameObjects;			//次の更新またはPlay開始時にシーンへ追加するゲームオブジェクト
	std::vector<std::unique_ptr<GameObject>> pendingDestroySceneGameObjects;	//シーン内の破壊待機のゲームオブジェクト予約生成の直前に破壊
	void AddPendingObjToSceneObj();		//待機オブジェクトをシーンオブジェクトに追加
	std::map<Layer, std::vector<GameObject*>>layerGameObjects;					//レイヤーごとのゲームオブジェクト
	std::vector<CameraComponent*> camComps;										//シーン内のカメラコンポーネント

protected:
	std::string sceneJsonPath = "";		//シーンの保存先のパス

public:
	std::map<std::string, PrefabInstanceRecord> prefabInstances;
	std::uint64_t GetSceneId() const { return mSceneId; }
	bool IsBuilding() const { return mBuildDepth != 0; }
	/** @brief 複数Instanceを含む構築全体でLifecycleを保留する */
	void BeginBuild();
	/** @brief 最外側の構築終了時に全Hierarchyを復元してAwakeを解禁する */
	void EndBuild(PropertyUpdateSource source = PropertyUpdateSource::SceneLoad);
	/** @brief Runtime親変更に依存せず保存情報でRootを識別する @param object 対象Object @return Prefab Rootならtrue */
	bool IsPrefabRoot(const GameObject& object) const;
	/** @brief 所属IDで対象を固定して全体を破棄予約する @param instanceId 対象Instance */
	void DestroyPrefabInstance(const std::string& instanceId);
	/** @brief 追加待ちも含めて所有Objectを列挙する @return 所有Objectの非所有参照 */
	std::vector<GameObject*> GetAllGameObjects() const;
	/** @brief ディスクScene向けにPrefabを参照形式で保存する @return SceneVersion2のデータ */
	nlohmann::json SerializeSceneFile();
	/** @brief Assetへ依存せず復元できる完全な開始前状態を保存する @return 完全Snapshot */
	nlohmann::json SerializePlaySnapshot();
	Scene();
	virtual ~Scene();

	void Instantiate(std::unique_ptr<GameObject>);	//生成
	void Destroy();
	GameObject* FindGameObject(std::string objName);	//オブジェクト名で検索
	GameObject* FindGameObjectByUUID(const std::string& uuid);	//UUIDで検索

	virtual void Init(std::vector<WindowManager*>& windows, const nlohmann::json* sceneSnapshot = nullptr);
	/** @brief Play開始時とPlay中の新規生成時に未開始のGameObjectを起動する */
	void StartRuntime();
	/** @brief Edit中に追加されたGameObjectとComponentの開始処理を行う */
	void StartEditor();
	/**
	 * @brief 編集に必要な更新と追加・削除だけを行う
	 * @param deltaTime 前フレームからの経過時間
	 */
	void UpdateEditor(float deltaTime);
	/**
	 * @brief ゲーム処理と追加・削除を行う
	 * @param deltaTime 前フレームからの経過時間
	 */
	void UpdateRuntime(float deltaTime);
	/**
	 * @brief Runtimeの進行を止め、追加したオブジェクトの初期化と編集操作だけを行う
	 * @param deltaTime SceneViewなどの編集操作に使う経過時間
	 */
	void UpdatePaused(float deltaTime);
	void DrawWorld(Renderer* renderer);
	/**
	 * @brief カメラの可視範囲に依存せず、Shadow対象のWorld Objectを描画する
	 * @param shadowRenderer Shadow Passの状態を管理するRenderer
	 */
	void DrawShadow(ShadowRenderer& shadowRenderer);
	void DrawDebug(Renderer* renderer);
	void DrawUI(Renderer* renderer);

	void SeparateLayer();			//ゲームオブジェクトがどのレイヤーに所属しているか振り分ける
	//void AddObject(std::unique_ptr<GameObject> obj) { sceneGameObjects.emplace_back(std::move(obj)); }
	std::vector<GameObject*>GetRawCurrentSceneGameObjects ()const;
	void SaveSceneObj();
	/**
	 * @brief ディスクへ書かず、現在のシーンを保存形式のJSONへ変換する
	 * @return 復元可能なシーンデータ
	 */
	nlohmann::json SerializeScene();
	/** @brief sceneJsonPathが指すシーンJSONファイルを読み込む */
	void LoadSceneFromFile();
	/**
	 * @brief ファイルまたはPlay開始前の保存状態から得たJSONでシーンを復元する
	 * @param sceneJson シーンデータ
	 */
	void LoadSceneFromJson(const nlohmann::json& sceneJson);
	std::vector<CameraComponent*> BindCameraWindow(std::vector<WindowManager*>& windows);
	void RequestSeparaterLayer() { isRequestSeparateLayer = true; }
	std::vector<CameraComponent*> GetSceneCameraComponents() { return  camComps; }
};

