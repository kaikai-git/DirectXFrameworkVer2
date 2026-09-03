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
     HINSTANCE m_hInst;   // インスタンスハンドル
     HWND m_hWnd;         // ウィンドウハンドル
     Renderer renderer;
     WindowDesc windowDesc;

     CameraComponent* mTargetCamera = nullptr;
public:
    bool MakeWindow(WindowDesc windowDesc);
    static LRESULT WndProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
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
