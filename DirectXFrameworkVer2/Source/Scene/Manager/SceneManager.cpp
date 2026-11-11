#include "SceneManager.h"
#include "DebugScene.h"
#include "AlphaScene.h"
#include "Scene/TitleScene.h"
#include "Scene/LoadingScene.h"
#include "Debugger.h"
#include "SoundManager.h"
#include "SoundEventSystem.h"
#include "InputAction.h"
#include "ScenePreloader.h"
#include "Shader.h"
#include <chrono>
#include <iostream>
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
    case SceneName::Loading:
        return "LoadingScene";
    default:
        return "Unknown";
    }
}

SceneManager::SceneManager()
    : mScenePreloader(std::make_unique<ScenePreloader>())
{

}
SceneManager::~SceneManager()
{
}

void SceneManager::Uninit()
{
    //ワーカーはDeviceとResourceManagerを使うため、それらの解放より前に止める。
    CancelSceneLoad();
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
    mPendingUsesLoadingScreen = false;
}

void SceneManager::RequestChangeSceneWithLoading(const SceneName& newScene)
{
    mPendingScene = newScene;
    mHasPendingSceneChange = true;
    mPendingUsesLoadingScreen = true;
}

bool SceneManager::IsSceneLoading() const
{
    return mIsSceneLoading;
}

bool SceneManager::IsSceneLoadReady() const
{
    return mIsSceneLoading && mScenePreloader->IsFinished();
}

float SceneManager::GetSceneLoadProgress() const
{
    return mIsSceneLoading ? mScenePreloader->GetProgress() : 0.0f;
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

	QueueLoadedSceneChange();

	if (mHasPendingSceneChange)
	{
		// 新しい遷移の要求は、進行中の読み込みより優先する。完了済みならワーカーの後始末だけで済む。
		CancelSceneLoad();

		const auto changeStartTime = std::chrono::steady_clock::now();

		// Editでは更新が止まりロード画面を動かせないため、ロード画面の要求でも同期で切り替える。
		const bool useLoadingScreen = mPendingUsesLoadingScreen && IsRuntimeSession();
		mPendingUsesLoadingScreen = false;
		if (!(useLoadingScreen ? BeginSceneLoad() : ApplySceneChange()))
		{
			// 遷移先を作れなかった場合は、従来どおりモード切替要求を次フレームに残す。
			return;
		}

		// Pause中のシーン変更でも新しいSceneはRuntimeとして初期化し、更新だけを止める。
		// ロード画面を使う場合は、先読みが終わった後のシーン変更で同じ処理を行う。
		if (!useLoadingScreen && IsRuntimeSession())
		{
			// Releaseの初回起動は直接Playになるため、StartRuntime前に復元用の状態を確保する。
			if (!mPlaySceneSnapshot) SavePlaySnapshot();
			mCurrentSceneObj->StartRuntime();
		}

		// シーン変更でメインスレッドが止まる長さの目安。組み立てもロード画面で行うべきかの判断に使う。
		const std::chrono::duration<float, std::milli> changeTime = std::chrono::steady_clock::now() - changeStartTime;
		std::cout << "SceneManager: changed to " << SceneNameToString(mCurrentScene) << " in " << changeTime.count() << "ms" << std::endl;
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

	// Editへ戻った後にワーカーが読み込みを続けないよう、先に止める。
	CancelSceneLoad();
	// Stopで作り直すときに編集したHLSLを反映できるよう、共有シェーダーを使わずコンパイルし直す。
	Shader::ClearCache();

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

	// Edit中のシーン切替は編集したHLSLを確認する手段でもあるため、共有シェーダーを使わずコンパイルし直す。
	if (IsEditMode())
	{
		Shader::ClearCache();
	}

	// EndFrameから呼ばれるため、描画側が旧Sceneを参照し終えた後に破棄できる。
	Debugger::GetInstance().ClearSelection();
	mCurrentSceneObj.reset();
	mCurrentSceneObj = std::move(nextScene);
	mCurrentScene = nextSceneName;
	mCurrentSceneObj->Init(mWindowManagers);
	return true;
}

bool SceneManager::BeginSceneLoad()
{
	const SceneName targetSceneName = mPendingScene;
	mHasPendingSceneChange = false;

	std::unique_ptr<Scene> loadingScene = CreateScene(SceneName::Loading);
	// JSONのパスを得るためだけに作る。GameObjectは先読みの後のシーン変更で、改めて作り直したシーンへ生成する。
	const std::unique_ptr<Scene> targetScene = CreateScene(targetSceneName);
	if (!loadingScene || !targetScene)
	{
		return false;
	}

	// EndFrameから呼ばれるため、描画側が旧Sceneを参照し終えた後に破棄できる。
	Debugger::GetInstance().ClearSelection();
	mCurrentSceneObj.reset();
	mCurrentSceneObj = std::move(loadingScene);
	mCurrentScene = SceneName::Loading;
	mSceneLoadTarget = targetSceneName;

	// ロード画面のComponentがStartRuntimeで切替を待たせられるよう、先に解除してから開始する。
	mIsSceneLoadCompletionHeld = false;
	mCurrentSceneObj->Init(mWindowManagers);
	mCurrentSceneObj->StartRuntime();

	// ResourceManagerとShaderはロックを持たないため、ロード画面の読み込みがすべて終わってからワーカーを起動する。
	mIsSceneLoading = true;
	mScenePreloader->Begin(targetScene->GetSceneJsonPath());
	return true;
}

void SceneManager::QueueLoadedSceneChange()
{
	// 別の遷移が予約済みならそちらを優先する。Pause中はロード画面も止まるので、切替もResumeまで待つ。
	if (!IsSceneLoadReady() || mIsSceneLoadCompletionHeld || mHasPendingSceneChange || !IsSimulationRunning())
	{
		return;
	}

	// 既存のシーン変更と同じ経路で生成する。ロード画面が暗転した後なので、生成中に止まっても見えない。
	mPendingScene = mSceneLoadTarget;
	mHasPendingSceneChange = true;
	mPendingUsesLoadingScreen = false;
}

void SceneManager::CancelSceneLoad()
{
	if (!mIsSceneLoading)
	{
		return;
	}
	mScenePreloader->Cancel();
	mIsSceneLoading = false;
	mIsSceneLoadCompletionHeld = false;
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

    case SceneName::Loading:
        return std::make_unique<LoadingScene>();

    default:
        return nullptr;
    }
}



Scene* SceneManager::GetCurrentScene()
{
	return mCurrentSceneObj.get();
}
