#pragma once
#include "PlatformWindows.h"

#include <cstdint>  //uint32_tを使用
#include <string>
#include <vector>
#include "Renderer.h"
#include "CameraComponent.h"

//32bitが便利らしい
constexpr uint32_t SCREEN_WIDTH = 1280;
constexpr uint32_t SCREEN_HEIGHT = 720;

enum class WindowType
{
    Scene,
    Game,
};

struct WindowDesc
{
    uint32_t width;
    uint32_t height;
    std::string title;
    bool resizable;
    WindowType windowType = WindowType::Game;
};

class WindowManager
{
private:
    static bool isOnec;// = false;
     static std::vector<WindowManager*> sWindows;   //現在作成されているすべてのWindowManagerを記録する共有リスト
     HINSTANCE m_hInst = nullptr;   // インスタンスハンドル
     HWND m_hWnd = nullptr;         // ウィンドウハンドル
     Renderer renderer;
     WindowDesc windowDesc;
     RECT mWindowedRect{};
     DWORD mWindowedStyle = 0;
     bool mFullscreen = false;
     bool mRendererReady = false;

     CameraComponent* mTargetCamera = nullptr;
public:
    bool MakeWindow(WindowDesc windowDesc);
    static LRESULT WndProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
    /**
     * @brief 現在のモニターに合わせて枠なし表示を切り替え、元のウィンドウ配置を保持する
     * @param fullscreen 枠なしフルスクリーンにする場合はtrue
     */
    void SetFullscreen(bool fullscreen);
    bool IsFullscreen() const { return mFullscreen; }
    void Draw();

    void UninitWindow();
    Renderer& GetRenderer()  { return renderer; }
    HWND GetWindowHandle() const { return m_hWnd; }
    WindowType GetWindowType() const { return windowDesc.windowType; }
    std::string GetWindowName()const { return windowDesc.title; }
    void SetTargetCamera(CameraComponent* cam) { mTargetCamera = cam; }
    CameraComponent* GetTargetCamera() const { return mTargetCamera; }
    static WindowManager* GetFocusedWindow();

};
