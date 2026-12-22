#pragma once
#include "WindowManager.h"



/**
 * @brief アプリケーション全体の起動から終了までを管理する
 *
 * main()から1つだけ作られ、ウィンドウとDirectXの準備、毎フレームのゲームループ、終了時の解放を受け持つ。
 * ゲームの中身（シーンの更新や描画）はGameクラスに任せる。
 */
class Application
{

private:
	// ゲーム画面を映すGameView。DebugビルドではImGuiもこのウィンドウに重ねる
	WindowManager mGameWindow;
	// シーンカメラだけを映す確認用のSceneView。Debugビルドだけで、非表示のまま作り、F4で出し入れする
	WindowManager mSceneWindow;

	std::vector<WindowManager*>mWindowManagers;	//作成したウィンドウ一覧

public:
	Application();
	~Application();

	/**
	 * @brief Componentの登録、DirectXの初期化、ウィンドウの作成を行う
	 * @return 初期化が完了した場合はtrue
	 */
	bool InitApp();

	/**
	 * @brief 初期化・ゲームループ・終了処理を順に実行する
	 */
	void Run();

	/**
	 * @brief ウィンドウが閉じられるまで、Windowsのメッセージ処理と、FrameRateSettingsの上限に従ったゲーム更新を繰り返す
	 */
	void MainLoop();

	/**
	 * @brief 依存の逆順にリソースを解放する
	 */
	void UninitApp();
};

