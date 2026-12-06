#include "Application.h"
#include "PlatformWindows.h"
#include "System/GameLoop/Game.h"
#include "Debugger.h"
#include "SceneManager.h"
#include "ResourceManager.h"
#include <chrono>
#include <iostream>
#include <iomanip>


Application::Application()
{
    // MainLoopのSleep(1)は、既定のままだと約15.6ミリ秒単位でしか起こされず、1フレーム（約16.7ミリ秒）を丸ごと寝過ごすことがあるため
    // タイマー精度を1ミリ秒に上げ、Sleep(1)がほぼ1ミリ秒で戻るようにする。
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
 * @details
 * - 全ウィンドウで共有するDirectXのデバイスを作る
 * - ゲーム画面を映すGameViewを作る
 * - Debugビルドだけ、エディタ用のSceneViewを作る
 * - Debugビルドだけ、SceneViewにエディタのGUI（ImGui）を表示できるようにする
 * @return 初期化が完了した場合true
 */
bool Application::InitApp()
{
    // 文字描画を含む共通描画基盤を、ウィンドウ生成より先に初期化する。
    const HRESULT hr = Renderer::InitDevice();
    

    // GameViewはプレイヤーが実際に見る画面なので、解像度が変わってUIの配置が崩れないよう大きさを固定する。
    // フルスクリーンの切り替え（F11・Alt+Enter）だけはできる。
    WindowDesc gameWindowDesc;
    gameWindowDesc.width = 1920;
    gameWindowDesc.height = 1080;
    gameWindowDesc.title = "GameView";
    gameWindowDesc.resizable = true;
    gameWindowDesc.windowType = WindowType::Game;

    //ウィンドウを指定条件で作成依頼
    mGameWindow.MakeWindow(gameWindowDesc);
    mWindowManagers.push_back(&mGameWindow);    //リストに追加

#ifdef _DEBUG
    // SceneViewは編集用のウィンドウなので、Debugビルドだけで作る。
    // Releaseでは作らないことで、プレイヤーに見えないウィンドウへシーンを毎フレーム描画する負荷も省く。
    WindowDesc sceneWindowDesc;
    sceneWindowDesc.width = 1920;
    sceneWindowDesc.height = 1080;
    sceneWindowDesc.title = "SceneView1";
    // SceneViewは編集作業に合わせて広げられるよう、枠のドラッグと最大化ボタンで大きさを変えられるようにする。
    sceneWindowDesc.resizable = true;
    sceneWindowDesc.windowType = WindowType::Scene;

    ////ウィンドウを指定条件で作成依頼
    mSceneWindow.MakeWindow(sceneWindowDesc);
    mWindowManagers.push_back(&mSceneWindow);    //リストに追加
#endif

#ifdef _DEBUG
    // SceneViewが作成された後に、そのHWNDを唯一のImGuiホストとして登録する。
    // ImGuiは1つのウィンドウにしか結び付けられないため、最初に見つかったSceneViewで登録を終える。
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


/**
 * @brief 初期化・ゲームループ・終了処理を順に実行する
 * @details
 * - ウィンドウとDirectXを初期化する
 * - 初期化に成功した場合だけ、ウィンドウが閉じられるまでゲームループを回す
 * - 初期化の成否にかかわらず終了処理を行う
 */
void Application::Run()
{
    //初期化
    bool isSucessInit = InitApp();

    if (isSucessInit)
    {

        MainLoop();
    }

    // 初期化が途中で失敗した場合も、それまでに作ったウィンドウやデバイスを解放するため必ず呼ぶ。
    UninitApp(); 
}


/**
 * @brief ウィンドウが閉じられるまで、Windowsのメッセージ処理とゲームの更新・描画を繰り返す
 * @details
 * - 1/60秒を計測する起点として、現在の時刻を記録
 * - ゲーム本体を作成
 * - Windowsからのメッセージ（ウィンドウ操作など）が届いていれば、ゲームより優先して処理
 * - メッセージが無いときは、前回のゲーム処理から1/60秒経っていれば、ゲームのループ処理を1回行う
 * - まだ1/60秒経っておらず、次のフレームまで余裕があるときは、Sleepで少し休んでCPUを空ける
 * - ウィンドウが閉じられてWM_QUITが届いたらループを抜ける
 */
void Application::MainLoop()
{

    MSG msg = {};

    // FPS固定用変数
    // 細かく時間を計れるsteady_clockを使う
    using Clock = std::chrono::steady_clock;
    constexpr std::chrono::duration<double> FrameDuration(1.0 / 60.0);    // 1フレームの長さ

    // Sleep(1)はタイマー精度を上げても2ミリ秒ほど寝ることがあるため、
    // 次のフレームまでの残りが2ミリ秒より短いときは寝かせない
    constexpr std::chrono::milliseconds SleepMargin(2);
    Clock::time_point previousFrameTime = Clock::now();    // 前回ゲームを処理した時刻


    Game game(mWindowManagers);//本番用ゲームループ


    while (msg.message != WM_QUIT)
    {
        if (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE))
        {
            TranslateMessage(&msg);
            DispatchMessage(&msg);


            // 「WM_QUIT」メッセージを受け取ったらループを抜ける
            if (msg.message == WM_QUIT)
            {
                break;
            }
        }
        else
        {
            const Clock::time_point now = Clock::now();
            // 1/60秒が経過したか判定経っていなければ何もせずループを回し直す
            if (now - previousFrameTime >= FrameDuration)
            {
                game.Update();     
                game.Draw();       
                game.EndFrame();   
                    
                // 次のフレームは今回処理を始めた時刻から1/60秒後とする。
                previousFrameTime = now;
            }
            // 時間を確認し続けるだけだとCPUの1コアを使い切ってしまうため、余裕がある間は休ませる
            // この間間に届いたメッセージは、起きた後の次のPeekMessageで処理される
            else if (FrameDuration - (now - previousFrameTime) > SleepMargin)
            {
                Sleep(1);
            }
        }
    }
}

/**
 * @brief アプリケーションが使ったものを、他から使われている物ほど後になる順番で解放する
 * @details
 * - シーンと、その中のGameObject・Componentを破棄する
 * - エディタのGUI（ImGui）が使っているDirectXのリソースを破棄する
 * - メッシュやテクスチャなど、読み込み済みのリソースのキャッシュを解放する
 * - 作成したウィンドウを閉じる
 * - DirectXのデバイスを解放する
 */
void Application::UninitApp()
{
    //Scene内コンポーネントを、参照先となる各シングルトンより先に破棄する。
    SceneManager::GetInstance().Uninit();

    //RendererがDeviceを解放する前に、ImGuiのDirectXリソースを破棄する。
    Debugger::GetInstance().Uninit();

    //StaticMeshやTextureなどのキャッシュをDeviceより先に解放する。
    ResourceManager::Clear();

    // 各ウィンドウの描画先もDeviceから作られているため、Deviceより先に解放する。
    for (auto& window : mWindowManagers)
    {
        if (window)
        {
            window->UninitWindow();
        }
    }

    Renderer::UninitDevice();
    mWindowManagers.clear();
}
