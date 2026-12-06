#pragma once
#include "vector"
#include "WindowManager.h"
#include "InputSystem.h"
#include "System/Render/RenderPipeline.h"
/**
 * @brief 
 * ゲームループを行う
 * Application::MainLoopから最小1/60秒ごとに呼ばれ1フレーム分の処理を行う
 */
class Game
{
private:
	 std::vector<WindowManager*> mWindowManagers;													// Applicationで作成したウィンドウの一覧。所有はしない
	 std::chrono::steady_clock::time_point mPreviousFrameTime = std::chrono::steady_clock::now();	// 前回のUpdateで経過時間を計った時刻
	InputSystem mInputSystem;																		// キーボード・マウス・ゲームパッドの入力

	RenderPipeline mRenderPipeline;																	//実際に描画を行うパイプライン
	 WindowType mActiveWindowType = WindowType::Game;											// 入力を受け付けるウィンドウの種類（GameViewかSceneViewか）

	 // 入力を受け付けるウィンドウ。エンジンのウィンドウ以外（ImGuiの分離ウィンドウなど）にフォーカスが移っても、直前のウィンドウを覚えておくために持つ。
	 WindowManager* mActiveInputWindow = nullptr;
public:
	/**
	 * @brief Componentの登録とアセット・音・入力の準備を行い、最初のシーンを読み込む
	 * @param windowManagers Applicationが作成したウィンドウの一覧
	 */
	Game(std::vector<WindowManager*> windowManagers);
	~Game();
	/**
	 * @brief 入力を受け付けるウィンドウを決めて入力を更新し、Edit・Play・Pauseに応じてシーンを1フレーム進める
	 */
	void Update();
	/**
	 * @brief 現在のシーンを全ウィンドウへ描画する
	 */
	void Draw();
	/**
	 * @brief フレーム中に予約された入力先の切り替えとシーン・Edit・Play・Pauseの切り替えを、フレームの最後にまとめて反映する
	 */
	void EndFrame();
};

