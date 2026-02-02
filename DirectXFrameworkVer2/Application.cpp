#include "Application.h"
#include "PlatformWindows.h"

Application::Application()
{
    timeBeginPeriod(1); //タイマー精度を1ミリ秒に設定
}

Application::~Application()
{
    timeEndPeriod(1); // タイマー精度を元に戻す
}

bool Application::InitApp()
{
    WindowDesc windowDesc;
    windowDesc.width = 600;
    windowDesc.height = 300;
    windowDesc.title = "test";
    windowDesc.resizable = false;

    //ウィンドウを指定条件で作成依頼
    windowManager.MakeWindow(windowDesc);


    WindowDesc windowDesc2;
    windowDesc2.width = 300;
    windowDesc2.height = 600;
    windowDesc2.title = "test2";
    windowDesc2.resizable = true;

    //ウィンドウを指定条件で作成依頼
    windowManager2.MakeWindow(windowDesc2);

    //正常終了
    return true;
}


void Application::Run()
{
    //初期化
    bool okfg = InitApp();

    if (okfg) 
    {

        MainLoop();
    }

    UninitApp(); // 終了処理
}


void Application::MainLoop()
{

    MSG msg = {};
    while (msg.message != WM_QUIT)
    {
        if (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE))
        {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
        else
        {
            // ゲーム更新・描画
        }
    }
}

void Application::UninitApp()
{
    // ウィンドウの登録を解除
   /* if (m_hInst != nullptr)
    {
        UnregisterClass(ClassName, m_hInst);
    }

    m_hInst = nullptr;
    m_hWnd = nullptr;*/
}