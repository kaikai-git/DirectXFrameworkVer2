#include "SceneManager.h"
#include "DebugScene.h"
#include "AlphaScene.h"
#include "Scene/TitleScene.h"
#include "Scene/LoadingScene.h"
#include "Scene/ParticleScene.h"
#include "Scene/NPCTestScene.h"
#include "Debugger.h"
#include "SoundManager.h"
#include "SoundEventSystem.h"
#include "InputAction.h"
#include "SceneBuilder.h"
#include "Shader.h"
#include <cassert>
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
    case SceneName::Particle:
        return "ParticleScene";
    case SceneName::NPCTest:
        return "NPCTestScene";
    default:
        return "Unknown";
    }
}

SceneManager::SceneManager()
    : mSceneBuilder(std::make_unique<SceneBuilder>())
{

}
SceneManager::~SceneManager()
{
}

void SceneManager::Uninit()
{
    //ワーカーはDeviceとResourceManagerを使い、作りかけのシーンもGPUリソースを持つため、それらの解放より前に止めて破棄する。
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
    return mIsSceneLoading && mSceneBuilder->IsFinished();
}

float SceneManager::GetSceneLoadProgress() const
{
    return mIsSceneLoading ? mSceneBuilder->GetProgress() : 0.0f;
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

	// 新しい遷移の要求がある場合はCanActivateBuiltSceneがfalseを返し、下の要求の処理が優先される。
	const bool activateBuiltScene = CanActivateBuiltScene();
	if (activateBuiltScene || mHasPendingSceneChange)
	{
		const auto changeStartTime = std::chrono::steady_clock::now();

		bool useLoadingScreen = false;
		bool isChanged = false;
		if (activateBuiltScene)
		{
			// ロード画面が暗転した後なので、配置と開始の間メインスレッドが止まっても見えない。
			isChanged = ActivateBuiltScene();
		}
		else
		{
			// 新しい遷移の要求は、進行中の生成より優先する。完了済みならワーカーの後始末と、使わなくなったシーンの破棄だけで済む。
			CancelSceneLoad();

			// Editでは更新が止まりロード画面を動かせないため、ロード画面の要求でも同期で切り替える。
			useLoadingScreen = mPendingUsesLoadingScreen && IsRuntimeSession();
			mPendingUsesLoadingScreen = false;
			isChanged = useLoadingScreen ? BeginSceneLoad() : ApplySceneChange();
		}
		if (!isChanged)
		{
			// 遷移先を作れなかった場合は、従来どおりモード切替要求を次フレームに残す。
			return;
		}

		// Pause中のシーン変更でも新しいSceneはRuntimeとして初期化し、更新だけを止める。
		// ロード画面を使う場合は、生成が終わった後のActivateBuiltSceneの後で同じ処理を行う。
		if (!useLoadingScreen && IsRuntimeSession())
		{
			// Releaseの初回起動は直接Playになるため、StartRuntime前に復元用の状態を確保する。
			if (!mPlaySceneSnapshot) SavePlaySnapshot();
			mCurrentSceneObj->StartRuntime();
		}

		// シーン変更でメインスレッドが止まる長さの目安。ロード画面の後は、配置とStartRuntimeだけにかかった時間になる。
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
	// 遷移先のシーンはここで作ってワーカーへ渡し、GameObjectを生成させる。現在のシーンになるのは生成が終わった後。
	std::unique_ptr<Scene> targetScene = CreateScene(targetSceneName);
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

	// キャッシュはmutexで守られているので順序は安全性に関係しないが、ロード画面の表示に使うアセットを先に読み終え、
	// ワーカーの読み込みと取り合わずに最初のフレームからロード画面を描けるよう、開始処理の後でワーカーを起動する。
	mIsSceneLoading = true;
	mSceneBuilder->Begin(std::move(targetScene));
	return true;
}

bool SceneManager::CanActivateBuiltScene() const
{
	// 別の遷移が予約済みならそちらを優先する。Pause中はロード画面も止まるので、切替もResumeまで待つ。
	return IsSceneLoadReady() && !mIsSceneLoadCompletionHeld && !mHasPendingSceneChange && IsSimulationRunning();
}

bool SceneManager::ActivateBuiltScene()
{
	// 壊れたシーンデータでTakeBuiltSceneが例外を投げても、読み込み中のまま残らないよう先に終了扱いにする。
	mIsSceneLoading = false;
	mIsSceneLoadCompletionHeld = false;
	std::unique_ptr<Scene> builtScene = mSceneBuilder->TakeBuiltScene();
	if (!builtScene)
	{
		return false;
	}

	// EndFrameから呼ばれるため、描画側がロード画面を参照し終えた後に破棄できる。
	Debugger::GetInstance().ClearSelection();
	mCurrentSceneObj.reset();
	mCurrentSceneObj = std::move(builtScene);
	mCurrentScene = mSceneLoadTarget;

	// 足りないカメラはGameObject::Instantiateで現在のシーンへ補われるため、現在のシーンにしてから配置する。
	// ワーカーで登録を遅らせたライトなどは、この後のStartRuntimeで登録される。
	mCurrentSceneObj->Attach(mWindowManagers);
	return true;
}

void SceneManager::CancelSceneLoad()
{
	if (!mIsSceneLoading)
	{
		return;
	}
	// ワーカーの終了を待ってから、作りかけのシーンをこのメインスレッドで破棄する。
	mSceneBuilder->Cancel();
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

    case SceneName::Particle:
        return std::make_unique<ParticleScene>();

    case SceneName::NPCTest:
        return std::make_unique<NPCTestScene>();

    default:
        return nullptr;
    }
}



Scene* SceneManager::GetCurrentScene()
{
	// ワーカーが生成中のGameObjectから呼ぶと、ロード画面のシーンを触ってしまい、メインスレッドとも競合する。
	// 生成先はScene::LoadGameObjectFromJsonが直接指定しているので、ここに来た場合は不具合としてDebugビルドで止める。
	assert(!SceneBuilder::IsBuildingOnThisThread());
	return mCurrentSceneObj.get();
}
