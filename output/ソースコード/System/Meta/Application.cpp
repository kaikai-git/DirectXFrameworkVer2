#include "Application.h"
#include "PlatformWindows.h"
#include "System/GameLoop/Game.h"
#include "Debugger.h"
#include "SceneManager.h"
#include "ResourceManager.h"
#include "System/GameLoop/FrameRateSettings.h"
#include <chrono>
#include <optional>
#include <iostream>
#include <iomanip>


Application::Application()
{
    // MainLoopのSleep(1)は、既定のままだと約15.6ミリ秒単位でしか起こされず、60FPSの1フレーム（約16.7ミリ秒）を丸ごと寝過ごすことがあるため
    // タイマー精度を1ミリ秒に上げ、Sleep(1)がほぼ1ミリ秒で戻るようにする。
    timeBeginPeriod(1); //タイマー精度を1ミリ秒に設定
}

Application::~Application()
{
    timeEndPeriod(1); // タイマー精度を元に戻す
}

/**
 * @brief GameViewを作成し、DebugビルドではそのウィンドウにImGuiを重ねて表示できるようにする
 * @details
 * - 全ウィンドウで共有するDirectXのデバイスを作る
 * - ゲーム画面を映すGameViewを作る
 * - Debugビルドだけ、シーンカメラを映すSceneViewを非表示で作る
 * - Debugビルドだけ、GameViewにエディタのGUI（ImGui）を表示できるようにする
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

    //ウィンドウを指定条件で作成依頼
    mGameWindow.MakeWindow(gameWindowDesc);
    mWindowManagers.push_back(&mGameWindow);    //リストに追加

#ifdef _DEBUG
    // Play中にプレイヤーの視点とシーンカメラを同時に見るための、2枚目のウィンドウ。
    // 普段は使わないので非表示で作り、F4で出し入れする（Game::HandleEditorShortcuts）。非表示の間は描画しない。
    // 起動時に作っておくのは、シーンを読み込むときに全ウィンドウへカメラを割り当てるため（Scene::BindCameraWindow）。
    // 途中で作ると、その時点のシーンのカメラを割り当て直す処理が別に必要になる。
    WindowDesc sceneWindowDesc;
    sceneWindowDesc.width = 1280;
    sceneWindowDesc.height = 720;
    sceneWindowDesc.title = "SceneView";
    sceneWindowDesc.resizable = true;
    sceneWindowDesc.showOnCreate = false;
    sceneWindowDesc.isSceneView = true;
    if (mSceneWindow.MakeWindow(sceneWindowDesc))
    {
        mWindowManagers.push_back(&mSceneWindow);
    }

    // ImGuiはGameViewに重ねて表示する。表示の切り替えはF1、PlayとPauseの切り替えはF2で行う（Game::Update）。
    Debugger::GetInstance().Init(
        mGameWindow.GetWindowHandle(),
        Renderer::GetDevice(),
        Renderer::GetDeviceContext());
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
 * - ゲーム本体を作成
 * - Windowsからのメッセージ（ウィンドウ操作など）が届いていれば、ゲームより優先して処理
 * - メッセージが無く、フレームレート上限が無いときは、待たずにゲームのループ処理を1回行う
 * - 上限があるときは、次のフレームの予定時刻を過ぎていればゲームのループ処理を1回行い、次の予定時刻を決める
 * - 予定時刻まで余裕があるときは、Sleepで少し休んでCPUを空ける
 * - ウィンドウが閉じられてWM_QUITが届いたらループを抜ける
 */
void Application::MainLoop()
{

    MSG msg = {};

    // 細かく時間を計れるsteady_clockを使う
    using Clock = std::chrono::steady_clock;

    // Sleep(1)はタイマー精度を上げても2ミリ秒ほど寝ることがあるため、
    // 次のフレームまでの残りが2ミリ秒より短いときは寝かせない
    constexpr std::chrono::milliseconds SleepMargin(2);
    Clock::time_point nextFrameTime = Clock::now();    // フレームレート上限があるとき、次にゲームを処理してよい時刻


    Game game(mWindowManagers);//本番用ゲームループ

    const auto runFrame = [&game]()
    {
        game.Update();
        game.Draw();
        game.EndFrame();
    };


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
            const std::optional<int> frameRateLimit = FrameRateSettings::GetFrameRateLimit();
            if (!frameRateLimit)
            {
                // 上限なしでは待たずに次のフレームへ進む。
                // 垂直同期が有効ならPresentが画面更新まで待つため、モニターのリフレッシュレートで頭打ちになる。
                runFrame();
            }
            else
            {
                const auto frameDuration = std::chrono::duration_cast<Clock::duration>(
                    std::chrono::duration<double>(1.0 / *frameRateLimit));
                const Clock::time_point now = Clock::now();
                // 予定時刻を過ぎていなければ何もせずループを回し直す
                if (now >= nextFrameTime)
                {
                    runFrame();

                    // 次の予定時刻は、今回の実際の開始時刻ではなく予定時刻から1フレーム後とする。
                    // 実際の開始時刻を基準にすると、Sleepの寝過ごしなどによる遅れが毎フレーム積み重なり、上限より低いFPSになるため。
                    nextFrameTime += frameDuration;

                    // 処理落ちや、上限なしから切り替えた直後で1フレーム以上遅れている場合は、
                    // 遅れを取り戻そうとして連続でフレームを処理しないよう、今回の開始時刻から数え直す。
                    if (nextFrameTime <= now)
                    {
                        nextFrameTime = now + frameDuration;
                    }
                }
                // 時間を確認し続けるだけだとCPUの1コアを使い切ってしまうため、余裕がある間は休ませる
                // この間に届いたメッセージは、起きた後の次のPeekMessageで処理される
                else if (nextFrameTime - now > SleepMargin)
                {
                    //このスレッドを最低1ミリ休める
                    Sleep(1);
                }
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
