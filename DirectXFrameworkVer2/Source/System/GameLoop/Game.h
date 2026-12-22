#pragma once
#include "vector"
#include "WindowManager.h"
#include "InputSystem.h"
#include "System/Render/RenderPipeline.h"
/**
 * @brief 
 * ゲームループを行う
 * Application::MainLoopから、FrameRateSettingsの垂直同期とフレームレート上限に従った間隔で呼ばれ、1フレーム分の処理を行う
 */
class Game
{
private:
	 std::vector<WindowManager*> mWindowManagers;													// Applicationで作成したウィンドウの一覧。所有はしない
	 std::chrono::steady_clock::time_point mPreviousFrameTime = std::chrono::steady_clock::now();	// 前回のUpdateで経過時間を計った時刻
	InputSystem mInputSystem;																		// キーボード・マウス・ゲームパッドの入力

	RenderPipeline mRenderPipeline;																	//実際に描画を行うパイプライン

	/**
	 * @brief F1でImGuiの表示を、F2でPlayとPauseを、F3でPlay中に映すカメラを、F4でSceneViewの表示を切り替える。Debugビルドだけで使う
	 */
	void HandleEditorShortcuts();

	/**
	 * @brief SceneViewを表示しているかを返す
	 * @return SceneViewを作成していて、F4で表示している場合はtrue
	 */
	bool IsSceneViewVisible() const;

	/**
	 * @brief Edit・Play・PauseとF3の切り替え、SceneViewかどうかに合わせて、各ウィンドウが映すカメラと、シーンカメラが操作を受け付けるかを決める
	 */
	void UpdateViewCameras();

	/**
	 * @brief 各ウィンドウのシーンカメラを、ゲームカメラと同じ位置・向きへ移動する
	 */
	void MatchSceneCameraToGameCamera();
public:
	/**
	 * @brief Componentの登録とアセット・音・入力の準備を行い、最初のシーンを読み込む
	 * @param windowManagers Applicationが作成したウィンドウの一覧
	 */
	Game(std::vector<WindowManager*> windowManagers);
	~Game();
	/**
	 * @brief 入力を更新してエディタのショートカットを処理し、Edit・Play・Pauseに応じてシーンを1フレーム進める
	 */
	void Update();
	/**
	 * @brief 現在のシーンを全ウィンドウへ描画する
	 */
	void Draw();
	/**
	 * @brief フレーム中に予約された入力先の切り替えとシーン・Edit・Play・Pauseの切り替えを、フレームの最後にまとめて反映する
	 *
	 * PlayからPauseへ切り替わったときは、F3でもSceneViewでもシーンカメラを映していなければ、シーンカメラをプレイヤーの視点へ合わせる。
	 * Playを抜けたときは、F3によるシーンカメラへの切り替えを戻す。
	 */
	void EndFrame();
};

