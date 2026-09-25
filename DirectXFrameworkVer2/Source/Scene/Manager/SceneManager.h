#pragma once
#include <memory>
#include <optional>
#include "Scene.h"
enum class EditorState
{
	Edit,
	Play
};
enum SCENE_NAME
{
	TITLE,
	TEST,
	TEST2,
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

	SCENE_NAME currentScene = TEST;		// 現在のシーン
	SCENE_NAME pendingScene = TEST;		// 次に変更するシーン
	bool hasPendingSceneChange = false;	// シーン変更が予約されているか
#ifdef _DEBUG
	EditorState editorState = EditorState::Edit;
#else
	EditorState editorState = EditorState::Play;
#endif
	std::optional<EditorState> pendingEditorState;	//nulloptは要求なし、Playは開始要求、EditはStop要求
	std::optional<nlohmann::json> playSceneSnapshot;//Play開始前のシーンの保存状態
	SCENE_NAME playStartScene = TEST;				//Play開始したシーンの種類

public:
	SceneManager(const SceneManager&) = delete;
	SceneManager& operator = (const SceneManager&) = delete;

	static SceneManager& GetInstance()
	{
		static SceneManager instance;
		return instance;
	}

	void RequestChangeScene(const SCENE_NAME& newScene);	//シーン遷移を予約する
	/** @brief フレーム終了時にStop、シーン変更、Play開始の順で予約を適用する */
	void ApplyPendingChanges();
	void Shutdown();										//終了前に現在のシーンを明示的に破棄する


	/** @brief フレーム終了時のPlay開始を予約する */
	void RequestEnterPlayMode();
	/** @brief フレーム終了時のEdit復帰を予約する */
	void RequestStopPlayMode();
	EditorState GetEditorState() const { return editorState; }
	bool IsPlaying() const { return editorState == EditorState::Play; }

	Scene* GetCurrentScene();	//現在のシーンを取得
	SCENE_NAME GetCurrentSceneName() const { return currentScene; }	//現在のシーン識別子を取得
	void SetWindowManager(std::vector<WindowManager*> _windowManagers) { windowManagers = _windowManagers; }
};

