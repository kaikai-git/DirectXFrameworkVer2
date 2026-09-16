#pragma once
#include <vector>
#include <memory>
#include <string>
#include <map>
#include "Layer.h"
class Renderer;
class ShadowRenderer;
class GameObject;
class CameraComponent;
class WindowManager;
class Scene
{
private:
	bool isRequestSeparateLayer = true;	//レイヤー分け依頼フラグ
	//ゲームオブジェクト配列
	std::vector<std::unique_ptr<GameObject>> sceneGameObjects;					//シーン内のゲームオブジェクト
	std::vector<std::unique_ptr<GameObject>> pendingSceneGameObjects;			//シーン内の生成待機のゲームオブジェクトUpdateの最後に生成
	std::vector<std::unique_ptr<GameObject>> pendingDestroySceneGameObjects;	//シーン内の破壊待機のゲームオブジェクト予約生成の直前に破壊
	void AddPendingObjToSceneObj();		//待機オブジェクトをシーンオブジェクトに追加
	std::map<Layer, std::vector<GameObject*>>layerGameObjects;					//レイヤーごとのゲームオブジェクト
	std::vector<CameraComponent*> camComps;										//シーン内のカメラコンポーネント

protected:
	std::string sceneJsonPath = "";		//シーンの保存先のパス

public:
	Scene();
	virtual ~Scene();

	void Instantiate(std::unique_ptr<GameObject>);	//生成
	void Destroy();
	GameObject* FindGameObject(std::string objName);	//オブジェクト名で検索
	GameObject* FindGameObjectByUUID(const std::string& uuid);	//UUIDで検索

	virtual void Init(std::vector<WindowManager*>& windows);
	void Update(float deltaTime);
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
	void LoadSceneObj();
	std::vector<CameraComponent*> BindCameraWindow(std::vector<WindowManager*>& windows);
	void RequestSeparaterLayer() { isRequestSeparateLayer = true; }
	std::vector<CameraComponent*> GetSceneCameraComponents() { return  camComps; }
};

