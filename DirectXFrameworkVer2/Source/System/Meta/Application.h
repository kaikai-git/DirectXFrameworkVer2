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
	WindowManager mGameWindow;			// ゲーム画面を映すGameView
	WindowManager mSceneWindow;			// エディタ用のSceneView。Debugビルドだけで作る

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
	 * @brief ウィンドウが閉じられるまで、Windowsのメッセージ処理と60FPS固定のゲーム更新を繰り返す
	 */
	void MainLoop();

	/**
	 * @brief 依存の逆順にリソースを解放する
	 */
	void UninitApp();
};

