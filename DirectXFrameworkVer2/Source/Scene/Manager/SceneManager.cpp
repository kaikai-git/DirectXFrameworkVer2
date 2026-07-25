#include "SceneManager.h"
#include "TestScene.h"
#include "TestScene2.h"

SceneManager::SceneManager()
{

}
SceneManager::~SceneManager()
{
}

void SceneManager::RequestChangeScene(const SCENE_NAME& newScene)
{
	//nextScene = newScene;
    if (currentSceneObj)
    {
        currentSceneObj.reset();    // メモリ解放 + nullptr
    }

    //シーンの生成
            //新しいシーンの初期化
    switch (newScene)
    {
        case TEST:
            currentSceneObj = std::make_unique<TestScene>();

            break;

        case TEST2:
            currentSceneObj = std::make_unique<TestScene2>();

            break;
    }

    currentScene = newScene;
    currentSceneObj->Init(windowManagers);
}

Scene* SceneManager::GetCurrentScene()
{
	return currentSceneObj.get();
}
