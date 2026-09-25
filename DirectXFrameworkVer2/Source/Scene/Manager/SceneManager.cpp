#include "SceneManager.h"
#include "TestScene.h"
#include "TestScene2.h"
#include "TitleScene.h"
#include "Debugger.h"
#include "SoundManager.h"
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
    pendingEditorState.reset();
    playSceneSnapshot.reset();
}

/**
 * @brief 描画終了後にPlayへ切り替える依頼を記録する
 */
void SceneManager::RequestEnterPlayMode()
{
    if (editorState == EditorState::Edit)
    {
        pendingEditorState = EditorState::Play;
    }
}

/**
 * @brief 描画終了後に開始前のシーンへ戻す依頼を記録する
 */
void SceneManager::RequestStopPlayMode()
{
    if (editorState == EditorState::Play)
    {
        pendingEditorState = EditorState::Edit;
    }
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
 * @brief 予約されたStop、シーン変更、Play開始を描画終了後に順番に適用する
 * シーン再生成中に描画側が古い参照を使わないよう、変更はフレームの最後に限る。
 */
void SceneManager::ApplyPendingChanges()
{
	// SnapshotがあるStop要求を最優先し、Play中のシーン変更予約をEditへ持ち込まない。
	if (pendingEditorState == EditorState::Edit && playSceneSnapshot)
	{
		ExitPlayMode();
		hasPendingSceneChange = false;
		pendingEditorState.reset();
		return;
	}

	if (hasPendingSceneChange)
	{
		if (!ApplySceneChange())
		{
			// 遷移先を作れなかった場合は、従来どおりモード切替要求を次フレームに残す。
			return;
		}

		// Play中に別シーンへ遷移したとき、その新しいシーンもRuntimeとして開始

		if (editorState == EditorState::Play)
		{
			currentSceneObj->StartRuntime();
		}
	}

	if (pendingEditorState == EditorState::Play)
	{
		EnterPlayMode();
	}
	pendingEditorState.reset();
}

/**
 * @brief EditからPlayへ切り替え、開始前の状態を保存してRuntimeを起動する
 */
void SceneManager::EnterPlayMode()
{
	if (editorState != EditorState::Edit || !currentSceneObj)
	{
		return;
	}

	SavePlaySnapshot();
	editorState = EditorState::Play;
	currentSceneObj->StartRuntime();
}

/**
 * @brief Stop時にPlay開始前のシーンを復元し、Editへ戻す
 */
void SceneManager::ExitPlayMode()
{
	// 旧Sceneの破棄前にサウンドと選択を解除
	SoundManager::GetInstance().StopAllBGM();
	Debugger::GetInstance().ClearSelection();
	std::unique_ptr<Scene> restoredScene = CreateScene(playStartScene);
	if (restoredScene)
	{
		currentSceneObj.reset();
		currentSceneObj = std::move(restoredScene);
		currentScene = playStartScene;
		// Init中のComponent追加をPlay扱いにしないため、復元前にEditへ切り替える。
		editorState = EditorState::Edit;
		currentSceneObj->Init(windowManagers, &*playSceneSnapshot);
	}
	playSceneSnapshot.reset();
}

/**
 * @brief 予約されたシーンを生成し、現在のシーンと入れ替えて初期化する
 * @return シーンの生成と切り替えに成功した場合はtrue
 */
bool SceneManager::ApplySceneChange()
{
	const SCENE_NAME nextSceneName = pendingScene;
	hasPendingSceneChange = false;

	std::unique_ptr<Scene> nextScene = CreateScene(nextSceneName);
	if (!nextScene)
	{
		return false;
	}

	// EndFrameから呼ばれるため、描画側が旧Sceneを参照し終えた後に破棄できる。
	Debugger::GetInstance().ClearSelection();
	currentSceneObj.reset();
	currentSceneObj = std::move(nextScene);
	currentScene = nextSceneName;
	currentSceneObj->Init(windowManagers);
	return true;
}

/**
 * @brief 現在のシーンを既存のJSON保存形式でメモリに記録する
 */
void SceneManager::SavePlaySnapshot()
{
	playSceneSnapshot = currentSceneObj->SerializeScene();
	playStartScene = currentScene;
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
