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
enum SCENE_NAME
{
	TITLE,
	DEBUG_SCENE,
	// 既存のAlphaSceneの識別値を維持し、デバッグ用シーンの整理による番号変更を避ける。
	ALPHA = 3,
};

//シーン識別子をデバッグ表示用の名前へ変換する
const char* SceneNameToString(SCENE_NAME sceneName);

class SceneManager
{
private:
	SceneManager();
	~SceneManager();

	std::unique_ptr<Scene> currentSceneObj;   // 通常シーン
	std::vector<WindowManager*> windowManagers;
	std::unique_ptr<Scene> CreateScene(SCENE_NAME sceneName);
	/** @brief Playへ切り替える前に現在のシーン状態を記録して起動する */
	void EnterPlayMode();
	/** @brief Play開始前の状態へシーンを復元してEditへ戻す */
	void ExitPlayMode();
	/** @brief 予約されたシーンを生成・初期化し、切り替えに成功したか返す */
	bool ApplySceneChange();
	/** @brief 現在のシーンをStop時の復元用に記録する */
	void SavePlaySnapshot();

	SCENE_NAME currentScene = ALPHA;		// 現在のシーン
	SCENE_NAME pendingScene = ALPHA;		// 次に変更するシーン
	bool hasPendingSceneChange = false;	// シーン変更が予約されているか
#ifdef _DEBUG
	EditorState editorState = EditorState::Edit;
#else
	EditorState editorState = EditorState::Play;
#endif
	std::optional<EditorState> pendingEditorState;	//nulloptは要求なし、Playは開始または再開、Pauseは一時停止、EditはStop
	std::optional<nlohmann::json> playSceneSnapshot;//Play開始前のシーンの保存状態
	SCENE_NAME playStartScene = ALPHA;				//Play開始したシーンの種類

public:
	SceneManager(const SceneManager&) = delete;
	SceneManager& operator = (const SceneManager&) = delete;

	static SceneManager& GetInstance()
	{
		static SceneManager instance;
		return instance;
	}

	void RequestChangeScene(const SCENE_NAME& newScene);	//シーン遷移を予約する
	/** @brief フレーム終了時にStopを優先し、シーン変更と開始・一時停止・再開を適用する */
	void ApplyPendingChanges();
	void Shutdown();										//終了前に現在のシーンを明示的に破棄する


	/** @brief フレーム終了時のPlay開始を予約する */
	void RequestEnterPlayMode();
	/** @brief Runtimeの状態を保持したまま、フレーム終了時の一時停止を予約する */
	void RequestPausePlayMode();
	/** @brief 初期化をやり直さず、フレーム終了時のRuntime再開を予約する */
	void RequestResumePlayMode();
	/** @brief フレーム終了時のEdit復帰を予約する */
	void RequestStopPlayMode();
	EditorState GetEditorState() const { return editorState; }
	bool IsEditMode() const { return editorState == EditorState::Edit; }
	bool IsRuntimeSession() const { return editorState == EditorState::Play || editorState == EditorState::Pause; }
	bool IsSimulationRunning() const { return editorState == EditorState::Play; }
	bool IsPaused() const { return editorState == EditorState::Pause; }

	Scene* GetCurrentScene();	//現在のシーンを取得
	SCENE_NAME GetCurrentSceneName() const { return currentScene; }	//現在のシーン識別子を取得
	void SetWindowManager(std::vector<WindowManager*> _windowManagers) { windowManagers = _windowManagers; }
};

