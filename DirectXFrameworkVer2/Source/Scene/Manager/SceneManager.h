#pragma once
#include <memory>
#include <optional>
#include "Scene.h"

// エディタの状態。状態によって、Componentのどの更新関数が呼ばれるかが変わる（AGENTS.mdの「更新関数の使い分け」を参照）
enum class EditorState
{
	Edit,	// 編集中。ゲームの時間は進まず、UpdateEditorだけが呼ばれる
	Play,	// 実行中。UpdateRuntimeでゲームが動く
	Pause	// 実行を一時停止して編集している状態。ゲームの状態は残したまま、時間だけを止める
};

// シーンの種類。CreateSceneでこの値からシーンのクラスを作る
enum class SceneName
{
	Title,		// タイトル画面
	DebugScene,	// 機能を個別に試すためのシーン
	// 既存のAlphaSceneの識別値を維持し、デバッグ用シーンの整理による番号変更を避ける。
	// 識別子はシーン一覧のボタンなどにEnumUtility::GetNameでそのまま表示されるため、シーンのクラス名にそろえる。
	AlphaScene = 3,
	LoadingScene = 4,	// シーンの切り替え中に表示するロード画面
	ParticleScene = 5,	// パーティクルの見た目を調整するためのシーン
	NPCTestScene = 6,	// 敵AIの挙動を確かめるためのシーン。AlphaSceneと同じステージから、起き上がり演出・屋根・画面のUIを外している
};

class SceneBuilder;

/**
 * @brief 現在のシーンを持ち、シーンの切り替えとEdit・Play・Pauseの切り替えを受け持つ

 */
class SceneManager
{
private:
	SceneManager();
	~SceneManager();

	std::unique_ptr<Scene> mCurrentSceneObj;	// 今更新・描画しているシーン。ロード中はロード画面のシーンになる
	std::vector<WindowManager*> mWindowManagers;

	/**
	 * @brief シーンの種類に対応するシーンのクラスを作る
	 * @param sceneName 作るシーンの種類
	 * @return 作成したシーン
	 */
	std::unique_ptr<Scene> CreateScene(SceneName sceneName);

	/** @brief Play開始前の状態を記録してから、EditからPlayへ切り替えてシーンを開始する */
	void EnterPlayMode();

	/** @brief Play開始前に記録した状態からシーンを作り直し、Editへ戻す */
	void ExitPlayMode();

	/**
	 * @brief 予約されたシーンを作り、ロード画面を挟まずにこのフレームの中で現在のシーンと入れ替える
	 * @return シーンを作って切り替えられた場合はtrue
	 */
	bool ChangeSceneImmediately();

	/**
	 * @brief ロード画面の後の入れ替えか、予約されたシーン変更を反映する
	 * @return 切り替えに失敗した場合はfalse。切り替えが無かった場合と成功した場合はtrue
	 */
	bool ApplySceneRequest();

	/** @brief Play中・Pause中なら、切り替えた新しいシーンを開始する */
	void StartChangedSceneRuntime();

	/** @brief Playの開始・再開と、Pauseの予約を反映する */
	void ApplyEditorStateRequest();

	/** @brief Stopで元へ戻せるよう、現在のシーンの状態をメモリに記録する */
	void SavePlaySnapshot();

	/**
	 * @brief 現在のシーンをロード画面へ切り替る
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
	* @return 切り替えた場合はtrue
	 */
	bool ActivateBuiltScene();

	/** @brief シーンの生成を中断し、作りかけのシーンを破棄する */
	void CancelSceneLoad();

	/** @brief 現在のシーンを破棄する */
	void ResetCurrentScene();

	SceneName mCurrentScene = SceneName::AlphaScene;		// 現在のシーンの種類
	SceneName mPendingScene = SceneName::AlphaScene;		// 次に切り替えるシーンの種類
	bool mHasPendingSceneChange = false;					// シーン変更が予約されているか
	bool mPendingUsesLoadingScreen = false;					// 予約されたシーン変更でロード画面を表示するか

	std::unique_ptr<SceneBuilder> mSceneBuilder;			// ロード画面の裏で次のシーンのGameObjectを生成する
	bool mIsSceneLoading = false;							// ロード画面を表示して次のシーンを生成している最中か
	SceneName mSceneLoadTarget = SceneName::AlphaScene;		// ロード画面の後に切り替えるシーン
	bool mIsSceneLoadCompletionHeld = false;				// ロード画面が切替を待たせているか
#ifdef _DEBUG
	// Debugはエディタで編集してからPlayするため、Editで始める。
	EditorState mEditorState = EditorState::Edit;
#else
	// Releaseにはエディタが無く、最初からPlayで始める。
	EditorState mEditorState = EditorState::Play;
#endif

	std::optional<EditorState> mPendingEditorState;		// 予約されたエディタ状態の切り替え
	std::optional<nlohmann::json> mPlaySceneSnapshot;	// Play開始前のシーンの状態。Stopでこの状態からシーンを作り直す
	SceneName mPlayStartScene = SceneName::AlphaScene;	// Playを開始したときのシーンの種類。Play中にシーンを移っても、Stopではこのシーンへ戻る

public:
	SceneManager(const SceneManager&) = delete;
	SceneManager& operator = (const SceneManager&) = delete;

	static SceneManager& GetInstance()
	{
		static SceneManager instance;
		return instance;
	}

	/**
	 * @brief ロード画面を挟まないシーン遷移を予約する
	 	 * @param newScene 遷移先のシーン
	 */
	void RequestChangeScene(const SceneName& newScene);

	/**
	 * @brief ロード画面を挟むシーン遷移を予約する
	 *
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
	 *ロード画面のLoadingScreenControllerが、最短表示時間とシーン遷移のフェードアウトを終えるまで切り替えを待たせるために使う
	 *  ロード画面のシーンにこれを呼ぶComponentが無ければ、待たせる者がいないため、読み込みが終わり次第切り替わる。
	 * @param isHeld 切替を待たせる場合true
	 */
	void SetSceneLoadCompletionHeld(bool isHeld) { mIsSceneLoadCompletionHeld = isHeld; }

	/**
	 * @brief 予約されたシーン変更と、Edit・Play・Pauseの切り替えをまとめて反映する
	 */
	void ApplyPendingChanges();

	/** @brief 読み込み中のワーカーを止め、現在のシーンを破棄する */
	void Uninit();

	/** @brief Editから、Playを開始する切り替えを予約する */
	void RequestEnterPlayMode();

	/** @brief ゲームの状態を残したまま、Playを一時停止する切り替えを予約する */
	void RequestPausePlayMode();

	/** @brief 初期化をやり直さず、一時停止したところからPlayを再開する切り替えを予約する */
	void RequestResumePlayMode();

	/** @briefPlay開始前の状態のEditへ戻す切り替えを予約する */
	void RequestStopPlayMode();

	EditorState GetEditorState() const { return mEditorState; }
	bool IsEditMode() const { return mEditorState == EditorState::Edit; }

	// PlayとPauseのどちらか。ゲームの状態が作られていて、Stopで元へ戻す必要がある間はtrue
	bool IsRuntimeSession() const { return mEditorState == EditorState::Play || mEditorState == EditorState::Pause; }

	// Playだけ。ゲームの時間が実際に進んでいる間はtrue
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
	SceneName GetCurrentSceneName() const { return mCurrentScene; }
	// シーンのカメラを割り当てるウィンドウを登録する。最初のシーンを作る前に、Gameのコンストラクタから呼ぶ
	void SetWindowManagers(const std::vector<WindowManager*>& windowManagers) { mWindowManagers = windowManagers; }
};
