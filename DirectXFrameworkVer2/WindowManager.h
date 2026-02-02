#pragma once
#include "PlatformWindows.h"

#include <cstdint>  //uint32_tを使用
#include <string>



//32bitが便利らしい
constexpr uint32_t SCREEN_WIDTH = 1280;
constexpr uint32_t SCREEN_HEIGHT = 720;


struct WindowDesc
{
    uint32_t width;
    uint32_t height;
    std::string title;
    bool resizable = true;
};

class WindowManager
{
private:

    static HINSTANCE m_hInst;   // インスタンスハンドル
    static HWND m_hWnd;         // ウィンドウハンドル

public:
    bool MakeWindow(WindowDesc windowDesc);
    static LRESULT WndProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
};
