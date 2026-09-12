#include "SceneManager.h"
#include "TestScene.h"
#include "TestScene2.h"
#include "TitleScene.h"
const char* SceneNameToString(SCENE_NAME sceneName)
{
    switch (sceneName)
    {
    case TITLE:
        return "Title";
    case TEST:
        return "TestScene";
    case TEST2:
        return "TestScene2";
    default:
        return "Unknown";
    }
}

SceneManager::SceneManager()
{

}
SceneManager::~SceneManager()
{
}

void SceneManager::Shutdown()
{
    //LightComponentやEnemyHearingのデストラクタが各管理システムへ
    //登録解除を行うため、シングルトンの自動破棄より前にSceneを破棄する。
    currentSceneObj.reset();
    windowManagers.clear();
    hasPendingSceneChange = false;
}

/**
 * @brief シーン遷移依頼を行う
 *依頼のみでフレームの最後でシーンの解放する
 * @param newScene
 */
void SceneManager::RequestChangeScene(const SCENE_NAME& newScene)
{
    // 同じシーンがすでに予約されている
    if (hasPendingSceneChange && pendingScene == newScene)
    {
        return;
    }

    // ここでは削除・生成を行わず、変更先だけを保存する
    pendingScene = newScene;
    hasPendingSceneChange = true;
}

/**
 * @brief 予約していたシーンに遷移する
 * 解放済みメモリにアクセスしないようにフレームの最後に処理をする
 */
void SceneManager::ApplyPendingSceneChange()
{
    if (!hasPendingSceneChange)
    {
        return;
    }

    // 予約されたシーン名を保存
    const SCENE_NAME nextSceneName =pendingScene;

    //予約を解除する
    hasPendingSceneChange = false;

    // 新しいシーンを生成
    std::unique_ptr<Scene> nextScene =CreateScene(nextSceneName);

    if (nextScene == nullptr)
    {
        return;
    }

    // EndFrameから呼ばれるため、
    // ここで古いシーンを破棄しても安全
    currentSceneObj.reset();

    // 新しいシーンへ所有権を移す
    currentSceneObj = std::move(nextScene);
    currentScene = nextSceneName;

    // 新しいシーンを初期化
    currentSceneObj->Init(windowManagers);
}

std::unique_ptr<Scene> SceneManager::CreateScene(SCENE_NAME sceneName)
{
    switch (sceneName)
    {
    case TEST:
        return std::make_unique<TestScene>();

    case TEST2:
        return std::make_unique<TestScene2>();

    case TITLE:
        return std::make_unique<TitleScene>();

    default:
        return nullptr;
    }
}



Scene* SceneManager::GetCurrentScene()
{
	return currentSceneObj.get();
}
