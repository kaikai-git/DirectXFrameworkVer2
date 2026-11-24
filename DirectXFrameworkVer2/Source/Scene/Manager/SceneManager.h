#pragma once
#include <memory>
#include <optional>
#include "Scene.h"
enum class EditorState
{
	Edit,
	Play,
	Pause
};
enum class SceneName
{
	Title,
	DebugScene,
	// 既存のAlphaSceneの識別値を維持し、デバッグ用シーンの整理による番号変更を避ける。
	// 識別子はシーン一覧のボタンなどにEnumUtility::GetNameでそのまま表示されるため、シーンのクラス名にそろえる。
	AlphaScene = 3,
	LoadingScene = 4,
	ParticleScene = 5,	// パーティクルの見た目を調整するためのシーン
	NPCTestScene = 6,	// 敵AIの挙動を確かめるためのシーン。AlphaSceneと同じステージから、起き上がり演出・屋根・画面のUIを外している
};

class SceneBuilder;

class SceneManager
{
private:
	SceneManager();
	~SceneManager();

	std::unique_ptr<Scene> mCurrentSceneObj;   // 通常シーン
	std::vector<WindowManager*> mWindowManagers;
	std::unique_ptr<Scene> CreateScene(SceneName sceneName);
	/** @brief Playへ切り替える前に現在のシーン状態を記録して起動する */
	void EnterPlayMode();
	/** @brief Play開始前の状態へシーンを復元してEditへ戻す */
	void ExitPlayMode();
	/** @brief 予約されたシーンを生成・初期化し、切り替えに成功したか返す */
	bool ApplySceneChange();
	/** @brief 現在のシーンをStop時の復元用に記録する */
	void SavePlaySnapshot();
	/**
	 * @brief 現在のシーンをロード画面へ切り替え、予約されたシーンのGameObjectをワーカーで生成し始める
	 * @return ロード画面と遷移先のシーンを作れた場合はtrue
	 */
	bool BeginSceneLoad();
	/**
	 * @brief ワーカーで生成したシーンへ、今のフレームで切り替えてよいかを返す
	 * @return 生成とロード画面の表示が終わり、ほかの遷移要求も無い場合はtrue
	 */
	bool CanActivateBuiltScene() const;
	/**
	 * @brief ワーカーで生成したシーンを受け取ってロード画面と入れ替え、シーンへ配置する
	 *
	 * 生成中に例外が起きていた場合は、読み込みを終えた状態にしてから投げ直す。
	 * @return 切り替えた場合はtrue
	 */
	bool ActivateBuiltScene();
	/** @brief シーンの生成を中断し、作りかけのシーンを破棄する。読み込み中でなければ何もしない */
	void CancelSceneLoad();
	/** @brief 現在のシーンと、そのシーンだけに有効なNavMeshを破棄する */
	void ResetCurrentScene();

	SceneName mCurrentScene = SceneName::AlphaScene;		// 現在のシーン
	SceneName mPendingScene = SceneName::AlphaScene;		// 次に変更するシーン
	bool mHasPendingSceneChange = false;	// シーン変更が予約されているか
	bool mPendingUsesLoadingScreen = false;	// 予約されたシーン変更でロード画面を表示するか

	std::unique_ptr<SceneBuilder> mSceneBuilder;	// ロード画面の裏で次のシーンのGameObjectを生成する
	bool mIsSceneLoading = false;			// ロード画面を表示して次のシーンを生成している最中か
	SceneName mSceneLoadTarget = SceneName::AlphaScene;	// ロード画面の後に切り替えるシーン
	bool mIsSceneLoadCompletionHeld = false;	// ロード画面が切替を待たせているか
#ifdef _DEBUG
	EditorState mEditorState = EditorState::Edit;
#else
	EditorState mEditorState = EditorState::Play;
#endif
	std::optional<EditorState> mPendingEditorState;	//nulloptは要求なし、Playは開始または再開、Pauseは一時停止、EditはStop
	std::optional<nlohmann::json> mPlaySceneSnapshot;//Play開始前のシーンの保存状態
	SceneName mPlayStartScene = SceneName::AlphaScene;				//Play開始したシーンの種類

public:
	SceneManager(const SceneManager&) = delete;
	SceneManager& operator = (const SceneManager&) = delete;

	static SceneManager& GetInstance()
	{
		static SceneManager instance;
		return instance;
	}

	void RequestChangeScene(const SceneName& newScene);	//シーン遷移を予約する
	/**
	 * @brief ロード画面を挟むシーン遷移を予約する
	 *
	 * Editでは更新が止まってロード画面を動かせないため、RequestChangeSceneと同じく即座に切り替える。
	 * @param newScene 遷移先のシーン
	 */
	void RequestChangeSceneWithLoading(const SceneName& newScene);
	/** @brief ロード画面を表示して次のシーンを読み込んでいる最中か @return 読み込み中ならtrue */
	bool IsSceneLoading() const;
	/** @brief シーンの生成が終わり、切替を待つだけの状態か @return 切替可能ならtrue */
	bool IsSceneLoadReady() const;
	/** @brief シーンの生成の進み具合を返す @return 0～1の割合。読み込み中でなければ0 */
	float GetSceneLoadProgress() const;
	/**
	 * @brief 読み込みが終わってもロード画面の表示を続けるかを設定する
	 *
	 * ロード画面のComponentが最低表示時間とフェードを終えるまで切替を待たせるために使う。
	 * 待たせるComponentが無いシーンでは、読み込みが終わり次第切り替わる。
	 * @param isHeld 切替を待たせる場合true
	 */
	void SetSceneLoadCompletionHeld(bool isHeld) { mIsSceneLoadCompletionHeld = isHeld; }
	/** @brief フレーム終了時にStopを優先し、シーン変更と開始・一時停止・再開を適用する */
	void ApplyPendingChanges();
	void Uninit();										//終了前に現在のシーンを明示的に破棄する


	/** @brief フレーム終了時のPlay開始を予約する */
	void RequestEnterPlayMode();
	/** @brief Runtimeの状態を保持したまま、フレーム終了時の一時停止を予約する */
	void RequestPausePlayMode();
	/** @brief 初期化をやり直さず、フレーム終了時のRuntime再開を予約する */
	void RequestResumePlayMode();
	/** @brief フレーム終了時のEdit復帰を予約する */
	void RequestStopPlayMode();
	EditorState GetEditorState() const { return mEditorState; }
	bool IsEditMode() const { return mEditorState == EditorState::Edit; }
	bool IsRuntimeSession() const { return mEditorState == EditorState::Play || mEditorState == EditorState::Pause; }
	bool IsSimulationRunning() const { return mEditorState == EditorState::Play; }
	bool IsPaused() const { return mEditorState == EditorState::Pause; }

	/**
	 * @brief 現在のシーンを取得する
	 *
	 * ロード中の現在のシーンはロード画面なので、ワーカーが生成中のGameObjectからは呼んではならない。
	 * Debugビルドでは、生成中のワーカーから呼ばれるとassertで止まる。
	 * @return 現在のシーン
	 */
	Scene* GetCurrentScene();
	SceneName GetCurrentSceneName() const { return mCurrentScene; }	//現在のシーン識別子を取得
	void SetWindowManager(std::vector<WindowManager*> windowManagers) { mWindowManagers = windowManagers; }
};

