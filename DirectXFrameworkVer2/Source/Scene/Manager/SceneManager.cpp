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

SceneManager::SceneManager()
    : mSceneBuilder(std::make_unique<SceneBuilder>())
{

}
SceneManager::~SceneManager()
{
}

/**
 * @brief 読み込み中のワーカーを止め、現在のシーンと切り替えの予約をすべて破棄する
 * @details
 * - ロード画面の裏で動いているシーン生成を止め、作りかけのシーンを破棄する
 * - 現在のシーンを破棄する
 * - ウィンドウの一覧と、シーン変更・状態切り替えの予約、Stop用に記録した状態を捨てる
 */
void SceneManager::Uninit()
{
    CancelSceneLoad();

    ResetCurrentScene();

    mWindowManagers.clear();
    mHasPendingSceneChange = false;
    mPendingEditorState.reset();
    mPlaySceneSnapshot.reset();
}

/**
 * @brief 現在のシーンを破棄する
 */
void SceneManager::ResetCurrentScene()
{
    // シーンだけに有効なNavMeshは、読み込んだNavMeshSurfaceがシーンと一緒に破棄されるときに消す。
    mCurrentSceneObj.reset();
}

/**
 * @brief 現在Editのときだけ、フレームの最後にPlayを開始する予約をする
 */
void SceneManager::RequestEnterPlayMode()
{
    // Play中・Pause中に開始し直すと、Stopで戻る先の記録が
	// 変更が加わったプレイモード中のシーンの状態で上書きされてしまうため、Editのときだけ受け付ける。
    if (mEditorState == EditorState::Edit)
    {
        mPendingEditorState = EditorState::Play;
    }
}

/**
 * @brief Play中・Pause中のときだけ、フレームの最後にEditへ戻す予約をする
 */
void SceneManager::RequestStopPlayMode()
{
    if (IsRuntimeSession())
    {
        mPendingEditorState = EditorState::Edit;
    }
}

/**
 * @brief Play中のときだけ、フレームの最後に一時停止する予約をする
 */
void SceneManager::RequestPausePlayMode()
{
    // 同じフレームで先にStopが押されていた場合
	// その予約をPauseで上書きするとStopが消えてしまうため、Stopの予約を残す。
    if (IsSimulationRunning() && mPendingEditorState != EditorState::Edit)
    {
        mPendingEditorState = EditorState::Pause;
    }
}

/**
 * @brief Pause中のときだけ、フレームの最後に一時停止したところから再開する予約をする
 */
void SceneManager::RequestResumePlayMode()
{
    //先に予約されたStop要求によるmPendingEditorStateの編集モードへの状態変更をを上書きしないようにする。
    if (IsPaused() && mPendingEditorState != EditorState::Edit)
    {
        mPendingEditorState = EditorState::Play;
    }
}

/**
 * @brief ロード画面を挟まないシーン遷移を予約する
 * @details
 * - 同じシーンへの遷移がすでに予約されていれば、何もせずに終了する
 * - 遷移先を記録し、ロード画面を使わない予約にする
 * @param newScene 遷移先のシーン
 */
void SceneManager::RequestChangeScene(const SceneName& newScene)
{
    // 同じシーンがすでに予約されている
    if (mHasPendingSceneChange && mPendingScene == newScene)
    {
        return;
    }

    // ここでは削除・生成を行わず、変更先だけを保存する。
    // 実際の切り替えは、更新と描画が古いシーンを使い終えた後のApplyPendingChangesで行う。
    mPendingScene = newScene;
    mHasPendingSceneChange = true;
    mPendingUsesLoadingScreen = false;
}

void SceneManager::RequestChangeSceneWithLoading(const SceneName& newScene)
{
    // RequestChangeSceneと違い、同じシーンが予約済みでも終了しない。
    // ロード画面なしで予約済みのシーンにロード画面を使う指定を上書きできるよう、毎回記録し直す。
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
 * @brief シーン変更とエディタ状態の切り替えの予約を、まとめて反映する
 * シーン再生成中に描画側が古い参照を使わないよう、変更はフレームの最後に限る。
 * @details
 * - Stopの予約があれば、Play開始前のシーンへ戻してEditにし、ほかの予約をすべて捨てて終了する
 * - シーンの切り替えを反映する。遷移先を作れなかった場合は、Play・Pauseの予約を次のフレームに残して終了する
 * - Play・Pauseの予約を反映する
 */
void SceneManager::ApplyPendingChanges()
{
	// Stop要求を最優先し、Pause中も含めたRuntimeのシーン変更予約をEditへ持ち込まない。
	// 万が一Stop用の記録が無い場合は戻る先が無いため、Stopとして処理しない
	if (mPendingEditorState == EditorState::Edit && mPlaySceneSnapshot)
	{
		ExitPlayMode();
		mHasPendingSceneChange = false;
		mPendingEditorState.reset();
		return;
	}

	if (!ApplySceneRequest())
	{
		return;
	}

	ApplyEditorStateRequest();
}

/**
 * @brief シーン変更を反映する
 * @details
 * - シーン変更の予約があれば、進行中の生成を中断する
 *   - Play中・Pause中にロード画面を使う予約なら、ロード画面へ切り替えて遷移先の生成を始める
 *   - それ以外は、その場で遷移先へ切り替えて開始する
 * - 予約が無く、ロード画面の裏で生成し終えたシーンへ切り替えてよければ、ロード画面と入れ替えて開始する
 * - どちらも無ければ、何もせずに終了する
 * - 切り替えた場合は、かかった時間を出力する
 * @return 切り替えに失敗した場合はfalse。切り替えが無かった場合と成功した場合はtrue
 */
bool SceneManager::ApplySceneRequest()
{
	const std::chrono::steady_clock::time_point changeStartTime = std::chrono::steady_clock::now();

	// ロード中でも、作り終えたシーンより新しい予約の方を優先するため、予約を先に調べる。
	if (mHasPendingSceneChange)
	{
		// 新しい遷移の要求は、進行中の生成より優先する
		CancelSceneLoad();

		//Editでは更新が止まりロード画面を動かせないため、ロード画面の要求でも同期で切り替える。
		const bool useLoadingScreen = mPendingUsesLoadingScreen && IsRuntimeSession();
		mPendingUsesLoadingScreen = false;

		if (useLoadingScreen)
		{
			//ここで開始するのはロード画面だけで、BeginSceneLoadの中で済んでいる。
			//遷移先のシーンはまだ生成中のため、生成が終わった後のActivateBuiltSceneの分岐で開始する。
			if (!BeginSceneLoad())
			{
				return false;
			}
		}
		else
		{
			//ロードを挟まないシーン遷移時
			if (!ChangeSceneImmediately())
			{
				return false;
			}
			StartChangedSceneRuntime();
		}
	}
	// 生成と暗転が終わり、Play中のときだけ、ロード画面の裏で作り終えたシーンをロード画面と入れ替える。
	else if (CanActivateBuiltScene())
	{
		// ロード画面の裏で生成したシーンは、入れ替えた後にここで開始する。
		if (!ActivateBuiltScene())
		{
			return false;
		}
		StartChangedSceneRuntime();
	}
	else
	{
		// 予約も、入れ替えるシーンも無いフレームでは、切り替えることが無い。
		return true;
	}

	// シーン変更でメインスレッドが止まる長さの目安。ロード画面の後は、配置とStartRuntimeだけにかかった時間になる。
	const std::chrono::duration<float, std::milli> changeTime = std::chrono::steady_clock::now() - changeStartTime;
	std::cout << "SceneManager: changed to " << EnumUtility::GetName(mCurrentScene) << " in " << changeTime.count() << "ms" << std::endl;
	return true;
}

/**
 * @brief Play中・Pause中なら、切り替えた新しいシーンを開始する
 * @details
 * - Editなら、開始せずに終了する
 * - Stop用の記録がまだ無ければ、今のシーンの状態を記録する
 * - 新しいシーンのGameObjectを開始する（StartRuntime）
 */
void SceneManager::StartChangedSceneRuntime()
{
	// Editでは開始せず、EditからPlayへ切り替えるときのEnterPlayModeで開始する。
	if (!IsRuntimeSession())
	{
		return;
	}

	// Pause中のシーン変更でも新しいSceneはRuntimeとして初期化し、更新だけを止める。
	// Play中のシーン移動では、Stopで戻る先をPlay開始時のシーンのままにするため、記録済みなら上書きしない。
	if (!mPlaySceneSnapshot)
	{
		SavePlaySnapshot();
	}
	mCurrentSceneObj->StartRuntime();
}

/**
 * @brief Playの開始・再開と、Pauseの予約を反映する
 * @details
 * - Playの予約なら、Pause中は再開し、Edit中はPlayを開始する
 * - Pauseの予約なら、音とゲームの操作を止めて一時停止する
 * - 処理した状態の切り替えの予約を消す
 */
void SceneManager::ApplyEditorStateRequest()
{
	//エディタモードにゲーム開始リクエストが有った時

	if (mPendingEditorState == EditorState::Play)
	{
		//現在がポーズ中の時
		if (IsPaused())
		{
			// 再開ではSnapshotも開始済みComponentも触らず、音声の再開成功後に時間を進める。
			if (SoundManager::GetInstance().ResumeAll()) mEditorState = EditorState::Play;
		}
		//編集中の時は1Playモード開始処理
		else
		{
			EnterPlayMode();
		}
	}
	//エディタモードにポーズリクエストが有った時
	else if (mPendingEditorState == EditorState::Pause && IsSimulationRunning())
	{
		SoundManager::GetInstance().PauseAll();
		mEditorState = EditorState::Pause;
		// Pause中はシーンカメラで編集するため、そのキー入力でプレイヤーが動かないよう、ゲームの操作をすぐに止める。
		// 再開後は、Game::UpdateがPlay中でImGuiが入力を使っていないときだけ有効に戻す。
		InputAction::SetEnabled(false);
	}
	mPendingEditorState.reset();
}

/**
 * @brief EditからPlayへ切り替え、開始前の状態を保存してRuntimeを起動する
 * @details
 * - Edit以外のとき、またはシーンが無いときは何もせずに終了する
 * - Stopで戻せるよう、今のシーンの状態を記録する
 * - Playに切り替えてから、シーンのGameObjectを開始する（StartRuntime）
 */
void SceneManager::EnterPlayMode()
{
	if (mEditorState != EditorState::Edit || !mCurrentSceneObj)
	{
		return;
	}

	SavePlaySnapshot();
	
	mEditorState = EditorState::Play;

	//StartRuntimeの途中でAddComponentされたComponentにも
	//StartEditorではなくStartRuntimeが呼ばれるよう開始より先にPlayへ切り替える。
	mCurrentSceneObj->StartRuntime();
}

/**
 * @brief Stop時にPlay開始前のシーンを復元し、Editへ戻す
 * @details
 * - Play開始時のシーンを作る。作れないか記録が無ければ、何もせずに終了する
 * - ロード画面の裏で動いているシーン生成を止め、シェーダーのキャッシュを消す
 * - 音を止めてから、Play中のシーンを破棄し、残っている音と敵に聞こえる音の予約を捨てる
 * - Editに切り替えてから、記録しておいた状態で新しいシーンを初期化する
 * - 次のPlayで音が鳴るよう、止めた音声エンジンを再開する
 */
void SceneManager::ExitPlayMode()
{
	// 戻る先のシーンを作れなかった場合は、Play中のシーンを壊さずそのまま続ける。
	std::unique_ptr<Scene> restoredScene = CreateScene(mPlayStartScene);
	if (!restoredScene || !mPlaySceneSnapshot) return;

	// Editへ戻った後にワーカーが読み込みを続けないよう、先に止める。
	CancelSceneLoad();
	// Stopで作り直すときに編集したHLSLを反映できるよう、共有シェーダーを使わずコンパイルし直す。
	Shader::ClearCache();

	// 破棄中に音が流れないよう全体を止め、旧Sceneの終了処理が終わってからVoiceと予約音を捨てる。
	SoundManager& sound = SoundManager::GetInstance();
	sound.PauseAll();
	// 選択中のGameObjectはこの後破棄されるため、Inspectorが破棄済みのGameObjectを表示しないよう先に選択を外す。
	Debugger::GetInstance().ClearSelection();
	ResetCurrentScene();
	sound.StopAll();
	SoundEventSystem::GetInstance().Clear();
	mCurrentSceneObj = std::move(restoredScene);
	mCurrentScene = mPlayStartScene;
	// Init中のComponent追加をRuntime扱いにしないため、復元前にEditへ切り替える。
	mEditorState = EditorState::Edit;
	InputAction::SetEnabled(false);
	// シーンのJSONファイルではなく、Play開始時に記録した状態から作り直す。
	// 保存していない編集もPlay前の状態として残っているため、Stopで編集内容が失われない。
	mCurrentSceneObj->Init(mWindowManagers, &*mPlaySceneSnapshot);
	mPlaySceneSnapshot.reset();
	// PauseからStopしても、次回Playの音声が停止したままにならないようエンジンを戻す。
	sound.ResumeAll();
}

/**
 * @brief 予約されたシーンを、ロード画面を挟まずにこのフレームの中で生成し、現在のシーンと入れ替えて初期化する
 * @details
 * - 予約を取り出して消し、そのシーンを作る。作れなければ終了する
 * - Edit中なら、シェーダーのキャッシュを消す
 * - エディタの選択を外して今のシーンを破棄し、新しいシーンと入れ替える
 * - 新しいシーンをJSONファイルから読み込んで初期化する
 * @return シーンの生成と切り替えに成功した場合はtrue
 */
bool SceneManager::ChangeSceneImmediately()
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
	ResetCurrentScene();
	mCurrentSceneObj = std::move(nextScene);
	mCurrentScene = nextSceneName;
	mCurrentSceneObj->Init(mWindowManagers);
	return true;
}

/**
 * @brief 現在のシーンをロード画面へ切り替え、予約されたシーンのGameObjectをワーカーで生成し始める
 * @details
 * - 予約を取り出して消し、ロード画面と遷移先のシーンを作る。どちらかを作れなければ終了する
 * - エディタの選択を外して今のシーンを破棄し、ロード画面を現在のシーンにする
 * - ロード画面を初期化して開始する
 * - ワーカーを起動し、遷移先のシーンのGameObjectを生成させる
 * @return ロード画面と遷移先のシーンを作れた場合はtrue
 */
bool SceneManager::BeginSceneLoad()
{
	const SceneName targetSceneName = mPendingScene;
	mHasPendingSceneChange = false;

	std::unique_ptr<Scene> loadingScene = CreateScene(SceneName::LoadingScene);
	// 遷移先のシーンはここで作ってワーカーへ渡し、GameObjectを生成させる。現在のシーンになるのは生成が終わった後。
	std::unique_ptr<Scene> targetScene = CreateScene(targetSceneName);

	if (!loadingScene || !targetScene)
	{
		return false;
	}

	// EndFrameから呼ばれるため、描画側が旧Sceneを参照し終えた後に破棄できる。
	Debugger::GetInstance().ClearSelection();
	ResetCurrentScene();
	mCurrentSceneObj = std::move(loadingScene);
	mCurrentScene = SceneName::LoadingScene;
	mSceneLoadTarget = targetSceneName;

	// ロード画面のComponentがStartRuntimeで切替を待たせられるよう、先に解除してから開始する。
	mIsSceneLoadCompletionHeld = false;
	mCurrentSceneObj->Init(mWindowManagers);
	mCurrentSceneObj->StartRuntime();

	// ロード画面のアセットは上のInit・StartRuntimeで読み終えている。
	// その後でワーカーを起動し、次のシーンの重い読み込みとキャッシュやディスクを取り合わずに、
	// 最初のフレームからロード画面を描けるようにする。
	mIsSceneLoading = true;
	mSceneBuilder->Begin(std::move(targetScene));

	return true;
}

bool SceneManager::CanActivateBuiltScene() const
{
	// 別の遷移が予約済みならそちらを優先する。Pause中はロード画面も止まるので、切替もResumeまで待つ。
	return IsSceneLoadReady() && !mIsSceneLoadCompletionHeld && !mHasPendingSceneChange && IsSimulationRunning();
}

/**
 * @brief ワーカーで生成したシーンを受け取ってロード画面と入れ替え、シーンへ配置する
 * @details
 * - 読み込みを終えた状態にしてから、ワーカーが生成したシーンを受け取る。受け取れなければ終了する
 * - エディタの選択を外してロード画面を破棄し、生成したシーンを現在のシーンにする
 * - 生成したGameObjectをシーンへ配置し、各ウィンドウへカメラを割り当てる
 * @return 切り替えた場合はtrue
 */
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
	ResetCurrentScene();
	mCurrentSceneObj = std::move(builtScene);
	mCurrentScene = mSceneLoadTarget;

	// 足りないカメラはGameObject::Instantiateで現在のシーンへ補われるため、現在のシーンにしてから配置する。
	// ワーカーで登録を遅らせたライトなどは、この後のStartRuntimeで登録される。
	mCurrentSceneObj->Attach(mWindowManagers);
	return true;
}

void SceneManager::CancelSceneLoad()
{
	//ロードシーンを挟まないシーン遷移なら処理しない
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
 * @brief 現在のシーンを、シーンのJSONファイルと同じ保存形式でメモリに記録する
 */
void SceneManager::SavePlaySnapshot()
{
	// ファイルへは書き込まない。Stopで戻すためだけの一時的な記録なので、Edit中に保存していない編集も含めて残す。
	mPlaySceneSnapshot = mCurrentSceneObj->SerializeScene();
	mPlayStartScene = mCurrentScene;
}

std::unique_ptr<Scene> SceneManager::CreateScene(SceneName sceneName)
{
    switch (sceneName)
    {
    case SceneName::DebugScene:
        return std::make_unique<DebugScene>();

    case SceneName::AlphaScene:
        return std::make_unique<AlphaScene>();

    case SceneName::Title:
        return std::make_unique<TitleScene>();

    case SceneName::LoadingScene:
        return std::make_unique<LoadingScene>();

    case SceneName::ParticleScene:
        return std::make_unique<ParticleScene>();

    case SceneName::NPCTestScene:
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
