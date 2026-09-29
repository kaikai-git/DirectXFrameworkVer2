#include "SceneManager.h"
#include "TestScene.h"
#include "TestScene2.h"
#include "Scene/TitleScene.h"
#include "Debugger.h"
#include "SoundManager.h"
#include "SoundEventSystem.h"
#include "InputAction.h"
#include "Prefab/PrefabManager.h"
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
    PrefabManager::GetInstance().ClearRequests();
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
    if (IsRuntimeSession())
    {
        pendingEditorState = EditorState::Edit;
    }
}

/**
 * @brief Stop予約を上書きせず、実行中のRuntimeを一時停止する依頼を記録する
 */
void SceneManager::RequestPausePlayMode()
{
    if (IsSimulationRunning() && pendingEditorState != EditorState::Edit)
    {
        pendingEditorState = EditorState::Pause;
    }
}

/** @brief Stop予約を上書きせず、一時停止中のRuntimeを再開する依頼を記録する */
void SceneManager::RequestResumePlayMode()
{
    if (IsPaused() && pendingEditorState != EditorState::Edit)
    {
        pendingEditorState = EditorState::Play;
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
 * @brief Stopを優先し、シーン変更と3状態の切替を描画終了後に適用する
 * シーン再生成中に描画側が古い参照を使わないよう、変更はフレームの最後に限る。
 */
void SceneManager::ApplyPendingChanges()
{
	// Stop要求を最優先し、Pause中も含めたRuntimeのシーン変更予約をEditへ持ち込まない。
	if (pendingEditorState == EditorState::Edit && playSceneSnapshot)
	{
		PrefabManager::GetInstance().ClearRequests();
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

		// Pause中のシーン変更でも新しいSceneはRuntimeとして初期化し、更新だけを止める。
		if (IsRuntimeSession())
		{
			// Releaseの初回起動は直接Playになるため、StartRuntime前に復元用の状態を確保する。
			if (!playSceneSnapshot) SavePlaySnapshot();
			currentSceneObj->StartRuntime();
		}
	}

    // 同FrameのPrefab操作を先に確定し、Apply成功後または失敗時のOverride保持状態をSnapshotへ記録する。
    PrefabManager::GetInstance().ProcessRequests(currentSceneObj.get());
    if (pendingEditorState == EditorState::Play)
    {
		if (IsPaused())
		{
			// 再開ではSnapshotも開始済みComponentも触らず、音声の再開成功後に時間を進める。
			if (SoundManager::GetInstance().ResumeAll()) editorState = EditorState::Play;
		}
		else
		{
			EnterPlayMode();
		}
	}
	else if (pendingEditorState == EditorState::Pause && IsSimulationRunning())
	{
		SoundManager::GetInstance().PauseAll();
		editorState = EditorState::Pause;
		InputAction::SetEnabled(false);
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
	std::unique_ptr<Scene> restoredScene = CreateScene(playStartScene);
	if (!restoredScene || !playSceneSnapshot) return;

	// 破棄中に音が流れないよう全体を止め、旧Sceneの終了処理が終わってからVoiceと予約音を捨てる。
	SoundManager& sound = SoundManager::GetInstance();
	sound.PauseAll();
	Debugger::GetInstance().ClearSelection();
	currentSceneObj.reset();
	sound.StopAll();
	SoundEventSystem::GetInstance().Clear();
	currentSceneObj = std::move(restoredScene);
	currentScene = playStartScene;
	// Init中のComponent追加をRuntime扱いにしないため、復元前にEditへ切り替える。
	editorState = EditorState::Edit;
	InputAction::SetEnabled(false);
	currentSceneObj->Init(windowManagers, &*playSceneSnapshot);
	playSceneSnapshot.reset();
	// PauseからStopしても、次回Playの音声が停止したままにならないようエンジンを戻す。
	sound.ResumeAll();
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
	playSceneSnapshot = currentSceneObj->SerializePlaySnapshot();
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
