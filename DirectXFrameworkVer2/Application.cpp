#include "Application.h"


Application::Application()
{
    timeBeginPeriod(1); //タイマー精度を1ミリ秒に設定
}

Application::~Application()
{
    timeEndPeriod(1); // タイマー精度を元に戻す
}

void Application::Init()
{
    //インスタンスハンドルを取得
    auto hInst = GetModuleHandle(nullptr);
}


void Application::Run()
{
    //初期化
    bool okfg = InitApp();
    if (okfg) { MainLoop(); }

    UninitApp(); // 終了処理
}


void Application::MainLoop()
{


}

void Application::UninitApp()
{
    // ウィンドウの登録を解除
    if (m_hInst != nullptr)
    {
        UnregisterClass(ClassName, m_hInst);
    }

    m_hInst = nullptr;
    m_hWnd = nullptr;
}