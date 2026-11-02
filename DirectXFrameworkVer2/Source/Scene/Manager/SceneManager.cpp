#include "SceneManager.h"
#include "DebugScene.h"
#include "AlphaScene.h"
#include "Scene/TitleScene.h"
#include "Debugger.h"
#include "SoundManager.h"
#include "SoundEventSystem.h"
#include "InputAction.h"
const char* SceneNameToString(SceneName sceneName)
{
    switch (sceneName)
    {
    case SceneName::Title:
        return "Title";
    case SceneName::DebugScene:
        return "DebugScene";
    case SceneName::Alpha:
        return "AlphaScene";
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

void SceneManager::Uninit()
{
    //LightComponentやEnemyHearingのデストラクタが各管理システムへ
    //登録解除を行うため、シングルトンの自動破棄より前にSceneを破棄する。
    mCurrentSceneObj.reset();
    mWindowManagers.clear();
    mHasPendingSceneChange = false;
    mPendingEditorState.reset();
    mPlaySceneSnapshot.reset();
}

/**
 * @brief 描画終了後にPlayへ切り替える依頼を記録する
 */
void SceneManager::RequestEnterPlayMode()
{
    if (mEditorState == EditorState::Edit)
    {
        mPendingEditorState = EditorState::Play;
    }
}

/**
 * @brief 描画終了後に開始前のシーンへ戻す依頼を記録する
 */
void SceneManager::RequestStopPlayMode()
{
    if (IsRuntimeSession())
    {
        mPendingEditorState = EditorState::Edit;
    }
}

/**
 * @brief Stop予約を上書きせず、実行中のRuntimeを一時停止する依頼を記録する
 */
void SceneManager::RequestPausePlayMode()
{
    if (IsSimulationRunning() && mPendingEditorState != EditorState::Edit)
    {
        mPendingEditorState = EditorState::Pause;
    }
}

/** @brief Stop予約を上書きせず、一時停止中のRuntimeを再開する依頼を記録する */
void SceneManager::RequestResumePlayMode()
{
    if (IsPaused() && mPendingEditorState != EditorState::Edit)
    {
        mPendingEditorState = EditorState::Play;
    }
}

/**
 * @brief シーン遷移依頼を行う
 *依頼のみでフレームの最後でシーンの解放する
 * @param newScene
 */
void SceneManager::RequestChangeScene(const SceneName& newScene)
{
    // 同じシーンがすでに予約されている
    if (mHasPendingSceneChange && mPendingScene == newScene)
    {
        return;
    }

    // ここでは削除・生成を行わず、変更先だけを保存する
    mPendingScene = newScene;
    mHasPendingSceneChange = true;
}

/**
 * @brief Stopを優先し、シーン変更と3状態の切替を描画終了後に適用する
 * シーン再生成中に描画側が古い参照を使わないよう、変更はフレームの最後に限る。
 */
void SceneManager::ApplyPendingChanges()
{
	// Stop要求を最優先し、Pause中も含めたRuntimeのシーン変更予約をEditへ持ち込まない。
	if (mPendingEditorState == EditorState::Edit && mPlaySceneSnapshot)
	{
		ExitPlayMode();
		mHasPendingSceneChange = false;
		mPendingEditorState.reset();
		return;
	}

	if (mHasPendingSceneChange)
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
			if (!mPlaySceneSnapshot) SavePlaySnapshot();
			mCurrentSceneObj->StartRuntime();
		}
	}

	if (mPendingEditorState == EditorState::Play)
	{
		if (IsPaused())
		{
			// 再開ではSnapshotも開始済みComponentも触らず、音声の再開成功後に時間を進める。
			if (SoundManager::GetInstance().ResumeAll()) mEditorState = EditorState::Play;
		}
		else
		{
			EnterPlayMode();
		}
	}
	else if (mPendingEditorState == EditorState::Pause && IsSimulationRunning())
	{
		SoundManager::GetInstance().PauseAll();
		mEditorState = EditorState::Pause;
		InputAction::SetEnabled(false);
	}
	mPendingEditorState.reset();
}

/**
 * @brief EditからPlayへ切り替え、開始前の状態を保存してRuntimeを起動する
 */
void SceneManager::EnterPlayMode()
{
	if (mEditorState != EditorState::Edit || !mCurrentSceneObj)
	{
		return;
	}

	SavePlaySnapshot();
	mEditorState = EditorState::Play;
	mCurrentSceneObj->StartRuntime();
}

/**
 * @brief Stop時にPlay開始前のシーンを復元し、Editへ戻す
 */
void SceneManager::ExitPlayMode()
{
	std::unique_ptr<Scene> restoredScene = CreateScene(mPlayStartScene);
	if (!restoredScene || !mPlaySceneSnapshot) return;

	// 破棄中に音が流れないよう全体を止め、旧Sceneの終了処理が終わってからVoiceと予約音を捨てる。
	SoundManager& sound = SoundManager::GetInstance();
	sound.PauseAll();
	Debugger::GetInstance().ClearSelection();
	mCurrentSceneObj.reset();
	sound.StopAll();
	SoundEventSystem::GetInstance().Clear();
	mCurrentSceneObj = std::move(restoredScene);
	mCurrentScene = mPlayStartScene;
	// Init中のComponent追加をRuntime扱いにしないため、復元前にEditへ切り替える。
	mEditorState = EditorState::Edit;
	InputAction::SetEnabled(false);
	mCurrentSceneObj->Init(mWindowManagers, &*mPlaySceneSnapshot);
	mPlaySceneSnapshot.reset();
	// PauseからStopしても、次回Playの音声が停止したままにならないようエンジンを戻す。
	sound.ResumeAll();
}

/**
 * @brief 予約されたシーンを生成し、現在のシーンと入れ替えて初期化する
 * @return シーンの生成と切り替えに成功した場合はtrue
 */
bool SceneManager::ApplySceneChange()
{
	const SceneName nextSceneName = mPendingScene;
	mHasPendingSceneChange = false;

	std::unique_ptr<Scene> nextScene = CreateScene(nextSceneName);
	if (!nextScene)
	{
		return false;
	}

	// EndFrameから呼ばれるため、描画側が旧Sceneを参照し終えた後に破棄できる。
	Debugger::GetInstance().ClearSelection();
	mCurrentSceneObj.reset();
	mCurrentSceneObj = std::move(nextScene);
	mCurrentScene = nextSceneName;
	mCurrentSceneObj->Init(mWindowManagers);
	return true;
}

/**
 * @brief 現在のシーンを既存のJSON保存形式でメモリに記録する
 */
void SceneManager::SavePlaySnapshot()
{
	mPlaySceneSnapshot = mCurrentSceneObj->SerializeScene();
	mPlayStartScene = mCurrentScene;
}

std::unique_ptr<Scene> SceneManager::CreateScene(SceneName sceneName)
{
    switch (sceneName)
    {
    case SceneName::DebugScene:
        return std::make_unique<DebugScene>();

    case SceneName::Alpha:
        return std::make_unique<AlphaScene>();

    case SceneName::Title:
        return std::make_unique<TitleScene>();

    default:
        return nullptr;
    }
}



Scene* SceneManager::GetCurrentScene()
{
	return mCurrentSceneObj.get();
}
