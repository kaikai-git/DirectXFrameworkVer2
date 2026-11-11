#pragma once
#include <vector>
#include <memory>
#include <string>
#include <map>
#include <nlohmann/json.hpp>
#include "Layer.h"
#include "Tag.h"
class Renderer;
class ShadowRenderer;
class GameObject;
class CameraComponent;
class WindowManager;
class Scene
{
private:
	bool mIsRequestSeparateLayer = true;	//レイヤー分け依頼フラグ
	//ゲームオブジェクト配列
	std::vector<std::unique_ptr<GameObject>> mSceneGameObjects;					//シーン内のゲームオブジェクト
	std::vector<std::unique_ptr<GameObject>> mPendingSceneGameObjects;			//次の更新またはPlay開始時にシーンへ追加するゲームオブジェクト
	std::vector<std::unique_ptr<GameObject>> mPendingDestroySceneGameObjects;	//シーン内の破壊待機のゲームオブジェクト予約生成の直前に破壊
	void AddPendingObjToSceneObj();		//待機オブジェクトをシーンオブジェクトに追加
	std::map<Layer, std::vector<GameObject*>>mLayerGameObjects;					//レイヤーごとのゲームオブジェクト
	std::vector<CameraComponent*> mCamComps;										//シーン内のカメラコンポーネント

protected:
	std::string mSceneJsonPath = "";		//シーンの保存先のパス

public:
	Scene();
	virtual ~Scene();

	void Instantiate(std::unique_ptr<GameObject>);	//生成
	void Destroy();
	GameObject* FindGameObject(std::string objName);	//オブジェクト名で検索
	GameObject* FindGameObjectByUUID(const std::string& uuid);	//UUIDで検索
	/**
	 * @brief 名前変更の影響を受けずに、指定したTagの破棄予定でない最初のGameObjectを探す
	 * @param tag 検索するGameObjectのTag
	 * @return 複数見つかった場合は最初の1つ、見つからなければnullptr
	 */
	GameObject* FindGameObjectWithTag(Tag tag);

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
	/**
	 * @brief UIレイヤー以外のGameObjectが持つ、ワールド空間のUIを描画する
	 * @param renderer 描画中ウィンドウのRenderer
	 */
	void DrawWorldUI(Renderer* renderer);
	/**
	 * @brief 不透明描画で分類したUI以外のレイヤーを半透明パスへ送る
	 * @param renderer 描画中ウィンドウのRenderer
	 */
	void DrawTransparent(Renderer* renderer);
	void DrawDebug(Renderer* renderer);
	void DrawUI(Renderer* renderer);

	void SeparateLayer();			//ゲームオブジェクトがどのレイヤーに所属しているか振り分ける
	//void AddObject(std::unique_ptr<GameObject> obj) { mSceneGameObjects.emplace_back(std::move(obj)); }
	std::vector<GameObject*>GetRawCurrentSceneGameObjects ()const;
	void SaveSceneObj();
	/**
	 * @brief ディスクへ書かず、現在のシーンを保存形式のJSONへ変換する
	 * @return 復元可能なシーンデータ
	 */
	nlohmann::json SerializeScene();
	/** @brief mSceneJsonPathが指すシーンJSONファイルを読み込む */
	void LoadSceneFromFile();
	/**
	 * @brief ファイルまたはPlay開始前の保存状態から得たJSONでシーンを復元する
	 * @param sceneJson シーンデータ
	 */
	void LoadSceneFromJson(const nlohmann::json& sceneJson);
	/**
	 * @brief シーンとプレハブで共通の形式からGameObjectを生成し、シーンへ追加する
	 * @param objData 1個のGameObjectの保存データ
	 * @return 追加したGameObject
	 */
	GameObject* LoadGameObjectFromJson(const nlohmann::json& objData);
	std::vector<CameraComponent*> BindCameraWindow(std::vector<WindowManager*>& windows);
	void RequestSeparateLayer() { mIsRequestSeparateLayer = true; }
	std::vector<CameraComponent*> GetSceneCameraComponents() { return  mCamComps; }
	const std::string& GetSceneJsonPath() const { return mSceneJsonPath; }
};

