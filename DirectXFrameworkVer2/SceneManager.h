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
	SCENE_NAME currentScene;


	SceneManager();
	~SceneManager();

	std::unique_ptr<Scene> currentSceneObj;   // 通常シーン
	std::vector<WindowManager*> windowManagers;

public:
	SceneManager(const SceneManager&) = delete;
	SceneManager& operator = (const SceneManager&) = delete;

	static SceneManager& GetInstance()
	{
		static SceneManager instance;
		return instance;
	}

	void RequestChangeScene(const SCENE_NAME& newScene);
	Scene* GetCurrentScene();	//現在のシーンを取得
	void SetWindowManager(std::vector<WindowManager*> _windowManagers) { windowManagers = _windowManagers; }
};

