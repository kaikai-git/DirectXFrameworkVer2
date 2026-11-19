#include "Application.h"
#include "PlatformWindows.h"
#include "System/GameLoop/Game.h"
#include "Debugger.h"
#include "SceneManager.h"
#include "ResourceManager.h"
#include "ComponentFactory.h"
#include <iostream>
#include <iomanip>


Application::Application()
{
    timeBeginPeriod(1); //タイマー精度を1ミリ秒に設定
}

Application::~Application()
{
    timeEndPeriod(1); // タイマー精度を元に戻す
}

/**
 * @brief ウィンドウを作成し、DebugビルドではSceneViewをImGuiの固定ホストとして初期化する
 *
 * ReleaseビルドではGameViewだけを作る。
 * @return 初期化が完了した場合true
 */
bool Application::InitApp()
{
    // ゲームとエディターのどちらも、シーン復元前に同じ型一覧を利用できるようにする。
    ComponentFactory::RegisterComponents();
    // 文字描画を含む共通描画基盤を、ウィンドウ生成より先に初期化する。
    const HRESULT hr = Renderer::InitDevice();
    

    WindowDesc windowDesc;
    windowDesc.width = 1920;
    windowDesc.height = 1080;
    windowDesc.title = "GameView";
    windowDesc.resizable = false;
    windowDesc.windowType = WindowType::Game;

    //ウィンドウを指定条件で作成依頼
    mWindowManager.MakeWindow(windowDesc);
    mWindowManagers.push_back(&mWindowManager);    //リストに追加

#ifdef _DEBUG
    // SceneViewは編集用のウィンドウなので、Debugビルドだけで作る。
    // Releaseでは作らないことで、プレイヤーに見えないウィンドウへシーンを毎フレーム描画する負荷も省く。
    WindowDesc windowDesc2;
    windowDesc2.width = 1920;
    windowDesc2.height = 1080;
    windowDesc2.title = "SceneView1";
    windowDesc2.resizable = true;
    windowDesc2.windowType = WindowType::Scene;

    ////ウィンドウを指定条件で作成依頼
    mWindowManager2.MakeWindow(windowDesc2);
    mWindowManagers.push_back(&mWindowManager2);    //リストに追加
#endif

    //WindowDesc windowDesc3;
    //windowDesc3.width = 1920;
    //windowDesc3.height = 1080;
    //windowDesc3.title = "SceneView2";
    //windowDesc3.resizable = true;
    //windowDesc3.windowType = WindowType::Scene;

    ////ウィンドウを指定条件で作成依頼
    //mWindowManager3.MakeWindow(windowDesc3);
    //mWindowManagers.push_back(&mWindowManager3);    //リストに追加

#ifdef _DEBUG
    // SceneViewが作成された後に、そのHWNDを唯一のImGuiホストとして登録する。
    for (WindowManager* window : mWindowManagers)
    {
        if (window && window->GetWindowType() == WindowType::Scene)
        {
            Debugger::GetInstance().Init(
                window->GetWindowHandle(),
                Renderer::GetDevice(),
                Renderer::GetDeviceContext());
            break;
        }
    }
#endif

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



    // FPS計測用変数
    int fpsCounter = 0;
    long long oldTick = GetTickCount64(); // 前回計測時の時間
    long long nowTick = oldTick; // 今回計測時の時間

    // FPS固定用変数
    LARGE_INTEGER liWork; // workがつく変数は作業用変数
    long long frequency;// どれくらい細かく時間をカウントできるか
    QueryPerformanceFrequency(&liWork);
    frequency = liWork.QuadPart;
    // 時間（単位：カウント）取得
    QueryPerformanceCounter(&liWork);
    long long oldCount = liWork.QuadPart;// 前回計測時の時間
    long long nowCount = oldCount;// 今回計測時の時間


    Game game(mWindowManagers);//本番用ゲームループ


    while (msg.message != WM_QUIT)
    {
        if (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE))
        {
            TranslateMessage(&msg);
            DispatchMessage(&msg);


            // 「WM_QUIT」メッセージを受け取ったらループを抜ける
            if (msg.message == WM_QUIT) {
                break;
            }
        }
        else
        {
            QueryPerformanceCounter(&liWork);// 現在時間を取得
            nowCount = liWork.QuadPart;
            // 1/60秒が経過したか？
            if (nowCount >= oldCount + frequency / 60)
            {
                game.Update();
                game.Draw();
                game.EndFrame();

                fpsCounter++; // ゲーム処理を実行したら＋１する
                oldCount = nowCount;
            }
        }
    }
}

void Application::UninitApp()
{
    //Scene内コンポーネントを、参照先となる各シングルトンより先に破棄する。
    SceneManager::GetInstance().Uninit();

    //RendererがDeviceを解放する前に、ImGuiのDirectXリソースを破棄する。
    Debugger::GetInstance().Uninit();

    //StaticMeshやTextureなどのキャッシュをDeviceより先に解放する。
    ResourceManager::Clear();

    for (auto& w : mWindowManagers)
    {
        if (w)
        {
            w->UninitWindow();
        }
    }

    Renderer::UninitDevice();
    mWindowManagers.clear();
}
