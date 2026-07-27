#pragma once
#include <memory>
#include "Scene.h"
enum SCENE_NAME
{
	TEST,
	TEST2,
};
class SceneManager
{
private:
	SceneManager();
	~SceneManager();

	std::unique_ptr<Scene> currentSceneObj;   // 通常シーン
	std::vector<WindowManager*> windowManagers;
	std::unique_ptr<Scene> CreateScene(SCENE_NAME sceneName);

	SCENE_NAME currentScene = TEST;		// 現在のシーン
	SCENE_NAME pendingScene = TEST;		// 次に変更するシーン
	bool hasPendingSceneChange = false;	// シーン変更が予約されているか

public:
	SceneManager(const SceneManager&) = delete;
	SceneManager& operator = (const SceneManager&) = delete;

	static SceneManager& GetInstance()
	{
		static SceneManager instance;
		return instance;
	}

	void RequestChangeScene(const SCENE_NAME& newScene);	//シーン遷移を予約する
	void ApplyPendingSceneChange();							//フレームの最後に予約したシーンに遷移する


	Scene* GetCurrentScene();	//現在のシーンを取得
	void SetWindowManager(std::vector<WindowManager*> _windowManagers) { windowManagers = _windowManagers; }
};

