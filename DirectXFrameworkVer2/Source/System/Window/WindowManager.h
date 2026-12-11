#pragma once
#include "PlatformWindows.h"
#include <string>
#include <vector>
#include "Renderer.h"
#include "CameraComponent.h"

/**
 * @brief ウィンドウを作るときの設定
 */
struct WindowDesc
{
    // 描画する領域（タイトルバーや枠を除いた中身）の大きさ。
    // 画面に収まらない場合、MakeWindowが縦横比を保って縮め、実際の大きさで上書きする。
    uint32_t width;
    uint32_t height;
    // タイトルバーに表示する名前。Windowsへ登録するウィンドウの種類の名前にも使うため、ウィンドウごとに違う名前にする。
    std::string title;
    // 枠のドラッグや最大化ボタンで、大きさを変えられるようにするか。
    bool resizable = false;
    // 作成した直後にウィンドウを表示するか。falseなら非表示のまま作り、SetVisibleで表示する。
    bool showOnCreate = true;
    // シーンカメラだけを映す確認用のウィンドウ（SceneView）か。
    // trueなら、閉じるボタンではアプリを終了せずにウィンドウを隠す。
    bool isSceneView = false;
};

/**
 * @brief Windowsのウィンドウ1つと、そこへ描画するRendererと映すカメラをまとめて管理する
 *
 * ウィンドウの作成、Windowsからのメッセージの受け取り、フルスクリーンの切り替え、終了時の解放を受け持つ。
 * 映すカメラはゲームカメラとシーンカメラの2つを持ち、どちらを映すかは外から切り替える。
 */
class WindowManager
{
private:
     // 現在作成されているすべてのWindowManagerを記録する共有リスト。
     // Windowsから受け取ったウィンドウの識別番号（HWND）から、対応するWindowManagerを探すために使う
     static std::vector<WindowManager*> sWindows;
     HINSTANCE mHInstance = nullptr;   //このプログラム自身を表す識別番号。ウィンドウの作成に使う
     HWND mHwnd = nullptr;             // このウィンドウを表す識別番号。Windowsへウィンドウの操作を頼むときに使う
     Renderer mRenderer;               //このウィンドウ専用の描画先（SwapChainなど）
     WindowDesc mWindowDesc;           //作成時の設定。大きさは実際のウィンドウの大きさに合わせて更新される

     // フルスクリーンを解除したときに元へ戻すため、フルスクリーンにする直前の位置・大きさと見た目の設定を記録
     RECT mWindowedRect{};
     DWORD mWindowedStyle = 0;
     bool mFullscreen = false;

     //描画先の準備が終わったか。準備前や解放後にサイズ変更の通知が来ても、描画先を作り直さないようにするために使う。
     bool mRendererReady = false;

     // Play中に映す、プレイヤーの視点などゲーム本来のカメラ
     CameraComponent* mGameCamera = nullptr;
     // Edit中・Pause中に映す、SceneCameraControllerで自由に動かせるカメラ。Releaseビルドでは割り当てない
     CameraComponent* mSceneCamera = nullptr;
     // ゲームカメラの代わりにシーンカメラを映すか
     bool mIsShowingSceneCamera = false;
public:
    /**
     * @brief ウィンドウを作成して表示し、描画先を準備する
     * @param windowDesc 希望する大きさとウィンドウの設定
     * @return ウィンドウを作成できた場合はtrue
     */
    bool MakeWindow(WindowDesc windowDesc);


    /**
     * @brief Windowsから届いたメッセージ（入力・サイズ変更・閉じる操作など）を処理する
     *
     * Windowsが呼び出す関数なので、どのWindowManager宛てかはhWndから探す。
     * @param hWnd メッセージが届いたウィンドウ
     * @param uMsg メッセージの種類
     * @param wParam メッセージごとの追加情報
     * @param lParam メッセージごとの追加情報
     * @return メッセージの種類ごとに決められた処理結果
     */
    static LRESULT WndProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
    /**
     * @brief 現在のモニターに合わせて枠なし表示を切り替え、元のウィンドウ配置を保持する
     * @param fullscreen 枠なしフルスクリーンにする場合はtrue
     */
    void SetFullscreen(bool fullscreen);
    bool IsFullscreen() const { return mFullscreen; }

    /**
     * @brief 描画先を解放してからウィンドウを閉じる
     */
    void UninitWindow();
    Renderer& GetRenderer()  { return mRenderer; }
    HWND GetWindowHandle() const { return mHwnd; }
    std::string GetWindowName()const { return mWindowDesc.title; }

    /**
     * @brief シーンカメラだけを映す確認用のウィンドウ（SceneView）かを返す
     * @return 作成時のWindowDescでisSceneViewを指定した場合はtrue
     */
    bool IsSceneView() const { return mWindowDesc.isSceneView; }

    /**
     * @brief ウィンドウが表示されているかを返す
     * @return 表示中ならtrue。SetVisibleや閉じるボタンで隠している間はfalse。最小化中は表示中として扱う
     */
    bool IsVisible() const;

    /**
     * @brief ウィンドウの表示と非表示を切り替える。表示するときは、操作中のウィンドウからフォーカスを奪わない
     * @param isVisible 表示する場合はtrue
     */
    void SetVisible(bool isVisible);
    void SetGameCamera(CameraComponent* camera) { mGameCamera = camera; }
    CameraComponent* GetGameCamera() const { return mGameCamera; }
    void SetSceneCamera(CameraComponent* camera) { mSceneCamera = camera; }
    CameraComponent* GetSceneCamera() const { return mSceneCamera; }
    void SetShowingSceneCamera(bool isShowing) { mIsShowingSceneCamera = isShowing; }

    /**
     * @brief シーンカメラを映しているかを返す
     * @return シーンカメラを映す設定で、シーンカメラが割り当てられている場合はtrue
     */
    bool IsShowingSceneCamera() const { return mIsShowingSceneCamera && mSceneCamera; }

    /**
     * @brief このウィンドウが今映しているカメラを返す
     * @return シーンカメラを映している場合はシーンカメラ、それ以外はゲームカメラ。どちらも無ければnullptr
     */
    CameraComponent* GetActiveCamera() const { return IsShowingSceneCamera() ? mSceneCamera : mGameCamera; }

    /**
     * @brief ユーザーが最後にクリックしたウィンドウを返す
     * @return エンジンのウィンドウが選ばれていればそのWindowManager。ImGuiの分離ウィンドウや他のアプリが選ばれている場合はnullptr
     */
    static WindowManager* GetFocusedWindow();

};
