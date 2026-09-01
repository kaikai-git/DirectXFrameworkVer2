#pragma once
#include <memory>
#include "Scene.h"
enum SCENE_NAME
{
	TITLE,
	TEST,
	TEST2,
};

//シーン識別子をデバッグ表示用の名前へ変換する
const char* SceneNameToString(SCENE_NAME sceneName);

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
	void Shutdown();										//終了前に現在のシーンを明示的に破棄する


	Scene* GetCurrentScene();	//現在のシーンを取得
	SCENE_NAME GetCurrentSceneName() const { return currentScene; }	//現在のシーン識別子を取得
	void SetWindowManager(std::vector<WindowManager*> _windowManagers) { windowManagers = _windowManagers; }
};

