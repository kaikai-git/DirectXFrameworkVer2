#pragma once
#include <vector>
#include <functional>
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

	/**
	 * @brief シーンデータからGameObjectを生成し、現在のシーンとして動かせる状態にする
	 *
	 * 生成（LoadSceneFromJson / LoadSceneFromFile）とAttachを続けて行う同期の経路。
	 * ロード画面ではこの2つを分け、生成だけをワーカーで行う（SceneBuilder参照）。
	 * @param windows カメラを割り当てるウィンドウ
	 * @param sceneSnapshot Stop時の復元に使う保存状態。nullptrならシーンのJSONファイルを読む
	 */
	virtual void Init(std::vector<WindowManager*>& windows, const nlohmann::json* sceneSnapshot = nullptr);
	/**
	 * @brief 生成済みのGameObjectをシーンへ配置し、各ウィンドウへカメラを割り当てる
	 *
	 * 足りないカメラはGameObject::Instantiateで現在のシーンへ補うため、
	 * このシーンを現在のシーンにした後で、メインスレッドから呼ぶこと。
	 * @param windows カメラを割り当てるウィンドウ
	 */
	void Attach(std::vector<WindowManager*>& windows);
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
	 */
	void UpdateRuntime();
	/** @brief 配置済みのオブジェクトへ非スケール更新を渡す */
	void UpdateUnscaled();
	/**
	 * @brief エディタのPause中に、Runtimeの進行を止めたまま、追加したオブジェクトの初期化と編集操作だけを行う（ゲーム内ポーズでは呼ばれない）
	 * @param deltaTime シーンカメラの移動などの編集操作に使う経過時間
	 */
	void UpdateEditorPaused(float deltaTime);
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
	 *
	 * 生成したGameObjectは待機リストに入るだけで、Attachまでシーンには配置されない。
	 * 現在のシーンやシングルトンに触れないため、ロード画面の裏のワーカーからも呼べる。
	 * @param sceneJson シーンデータ
	 * @param beforeEachObject 各GameObjectを生成する前に、その番号で呼ぶ処理。falseを返すとそこで生成をやめる。空なら最後まで生成する
	 */
	void LoadSceneFromJson(const nlohmann::json& sceneJson, const std::function<bool(size_t objectIndex)>& beforeEachObject = {});
	/**
	 * @brief シーンとプレハブで共通の形式からGameObjectを生成し、このシーンの待機リストへ追加する
	 *
	 * 追加先は現在のシーンではなく常にこのシーンなので、まだ現在のシーンになっていない生成中のシーンにも使える。
	 * @param objData 1個のGameObjectの保存データ
	 * @return 追加したGameObject
	 */
	GameObject* LoadGameObjectFromJson(const nlohmann::json& objData);
	/**
	 * @brief 各ウィンドウへ、Play中に映すゲームカメラとEdit中・Pause中に映すシーンカメラを割り当てる
	 * @param windows カメラを割り当てるウィンドウ
	 * @return シーンに元から存在したCameraComponentの一覧
	 */
	std::vector<CameraComponent*> BindCameraWindow(std::vector<WindowManager*>& windows);
	void RequestSeparateLayer() { mIsRequestSeparateLayer = true; }
	std::vector<CameraComponent*> GetSceneCameraComponents() { return  mCamComps; }
	const std::string& GetSceneJsonPath() const { return mSceneJsonPath; }
};

