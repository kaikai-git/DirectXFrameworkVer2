#include "Game.h"
#include "DebugInput.h"
#include "SceneManager.h"
#include "GameTime.h"
#include "Debugger.h"
#include "CameraComponent.h"
#include "GameObject.h"
#include "Asset/AssetRegistry.h"
#include "DebugDraw.h"
#include "InputAction.h"
#include "SceneCameraController.h"
#include "Transform.h"
#include "SoundEventSystem.h"
#include "SoundDataBase.h"
#include "CursorLock.h"
#include "WindowManager.h"
#include "ComponentFactory.h"
#include <chrono>
/**
 * @brief Componentの登録とアセット・音・入力の準備を行い、最初のシーンを読み込む
 * @details
 * - シーンの読み込みとエディタのComponent追加で使うため、全Componentの型をFactoryへ登録する
 * - assetsフォルダのアセット一覧と、効果音・BGMのデータを読み込む
 * - シーンの描画先として、ウィンドウの一覧をSceneManagerへ渡す
 * - 最初のシーン（DebugはAlphaScene、Releaseはタイトル）を予約し、その場で反映する
 * - キーボード・マウス・ゲームパッドの入力を使えるようにする
 * @param windowManagers Applicationが作成したウィンドウの一覧
 */
Game::Game(std::vector<WindowManager*> windowManagers)
{
    // ゲームとエディターのどちらも、シーン復元前に同じ型一覧を利用できるようにする。
    // シーンのJSONは型名からComponentを作るため、下のApplyPendingChangesで最初のシーンを読み込むより前に登録する。
    ComponentFactory::RegisterComponents();

    // シーンの読み込みでモデルや音を参照するため、シーンより先にアセットと音のデータを用意する。
    AssetRegistry::GetInstance().Init("assets");
    SoundDataBase::GetInstance().Init();
    SceneManager::GetInstance().SetWindowManagers(windowManagers);

#ifdef _DEBUG
    // Debugはエディターで編集することの多いステージを開く。
    // Editで始まるため、ロード画面付きの要求でも同期で読み込まれる。
    SceneManager::GetInstance().RequestChangeSceneWithLoading(SceneName::AlphaScene);
#else
    // Releaseはプレイヤーが遊ぶ流れどおりタイトルから始める
     SceneManager::GetInstance().RequestChangeScene(SceneName::Title);
#endif
    // 通常、シーンの切り替えはEndFrameで反映されるが、そのままだと最初のシーンのUpdateの時点でシーンが無い
    // 最初の1回だけは、ここで即座に反映して、最初のフレームからシーンを更新・描画できるようにする。
    SceneManager::GetInstance().ApplyPendingChanges();  //最初のシーンみ即時反映

	DebugInput::Create();
    mInputSystem.Init();

    mWindowManagers = windowManagers;
}

/**
 * @brief エディタ状態で更新を振り分け、Play中は非スケール更新で受けたポーズ要求をゲーム更新の前に反映する
 * @details
 * - Play中で、F3で映したシーンカメラを右ボタンで操作しておらず、SceneViewを操作しておらず、ImGuiが文字入力やマウスを使っていないときだけ、ゲームの操作を受け付けるようにする
 * - Debugビルドでは、F1・F2などのエディタ操作をどの状態でも受け付けるようにする
 * - 入力を更新し、F1〜F4のショートカットを処理する
 * - Edit・Play・PauseとF3の切り替え、SceneViewかどうかに合わせて、映すカメラとシーンカメラの操作の可否を決める
 * - 前回のUpdateからの経過時間を求め、Edit・Play・Pauseに応じてシーンの更新関数を呼び分ける
 * - Play中にシーンカメラを右ボタンで操作しておらず、SceneView以外のこのアプリのウィンドウを操作していて、ImGuiがマウスを使っていないときだけ、マウスカーソルを画面に固定する
 * - Updateにかかった時間を、エディタの負荷表示へ送る
 */
void Game::Update()
{
    SceneManager& sceneManager = SceneManager::GetInstance();
    Debugger& debugger = Debugger::GetInstance();

    // ImGuiへ文字を入力している間や、ImGuiのウィンドウをマウスで操作している間に、
    // そのキーやクリックでプレイヤーが動いたり攻撃したりしないよう、ゲームの操作を止める。
    // ImGuiの入力状態は前フレームの描画中に決まった値だが、1フレーム遅れても操作に支障は無い。
    const bool isImGuiUsingInput = debugger.IsTextInputActive() || debugger.IsUsingMouse();
    // F3でPlay中にシーンカメラを映している間は、右ボタンを押している間だけWASDとマウスをシーンカメラの操作に使い、
    // 離している間はプレイヤーを操作できるようにする。トップビューで見ながらプレイヤーを動かすため。
    // キーボードとマウスが1組しか無く、シーンカメラの操作とプレイヤーの移動・視点が同じ入力になるため、
    // 右ボタンを押している間はゲームの操作を止める。マウスの視点操作はRaw Inputの移動量を読むため、
    // 止めないとシーンカメラを回したマウスの動きでプレイヤーの向きまで変わってしまう。
    const bool isOperatingSceneCameraInPlay =
        debugger.IsSceneCameraInPlay() && SceneCameraController::IsOperationButtonDown();
    // F4で出したSceneViewを操作している間は、そのウィンドウでシーンカメラを動かすためにキーとマウスを使う。
    // キー入力はどのウィンドウを操作していても読めてしまうため、ゲームの操作を止め、GameViewを選び直したときだけプレイヤーを動かす。
    WindowManager* focusedWindow = WindowManager::GetFocusedWindow();
    const bool isSceneViewFocused = focusedWindow && focusedWindow->IsSceneView();
    InputAction::SetEnabled(sceneManager.IsSimulationRunning() && !isImGuiUsingInput && !isOperatingSceneCameraInPlay &&
        !isSceneViewFocused);

#ifdef _DEBUG
    // ウィンドウが1枚なので、操作中のウィンドウでエディタの操作とゲームの操作を分けられない。
    // F1・F2などのエディタ操作はどの状態でも受け付け、ゲームの操作と重なるキー（シーンカメラのWASDなど）は
    // それぞれの処理がPlay中かを見て止める。Releaseビルドにはエディタが無いため、無効のままにする。
    DebugInput::SetEnabled(true);
#endif

    //入力更新
    // シーンの更新でこのフレームの入力を読めるよう、シーンの更新より先に行う。
    DebugInput::Update();       //デバッグ用入力更新
    mInputSystem.Update();      //ゲーム内容入力更新

#ifdef _DEBUG
    HandleEditorShortcuts();
#endif

    // シーンの更新でシーンカメラが操作を受け付けるかを決めるため、シーンの更新より先に行う。
    UpdateViewCameras();

    const auto frameStart = std::chrono::steady_clock::now();

    //前回のUpdate開始から今回のUpdate開始までの経過時間
    float deltaTime =std::chrono::duration<float>(frameStart - mPreviousFrameTime).count();

    mPreviousFrameTime = frameStart;

    //ブレークポイントやウィンドウ移動などで、
    // 極端に大きい値になるのを防ぐ
    deltaTime = (std::min)(deltaTime, 0.1f);

    // 指定時間表示するデバッグ線の残り時間を更新する。
    // Scene更新より先に行い、このフレームで新しく追加された線は必ず一度描画する。
    DebugDraw::Update(deltaTime);

    // エディタの負荷表示で使うため、フレームの開始時刻と、シーン更新の開始時刻を記録する。
    Debugger::GetInstance().RecordFrameStart();

    const auto updateStart = std::chrono::steady_clock::now();

    if (Scene* scene = sceneManager.GetCurrentScene())
    {
        // PauseではRuntime Updateを呼ばず、実時間を編集操作だけに渡す。
        switch (sceneManager.GetEditorState())
        {
        case EditorState::Edit:
            scene->UpdateEditor(deltaTime);
            break;

        case EditorState::Play:
            // このフレームの経過時間と時間倍率を確定し、全オブジェクトが同じ値を使えるようにする。
            Time::BeginFrame(deltaTime);
            // ポーズ画面の操作など、ゲーム内ポーズ中も動かす処理を先に更新する。
            // ここでポーズが要求された場合も、続くゲームの更新の前に反映される。
            scene->UpdateUnscaled();

            // ゲーム内ポーズ中や時間倍率が0のときはGetDeltaTimeが0になるため、ゲームの更新を止める
            if (Time::GetDeltaTime() > 0.0f)
            {
                scene->UpdateRuntime();

                //このフレームのゲーム更新で発生した音を、プレイヤーからの距離で音量を調整して再生し、発生した音の記録を空にする。
                //音の再生管理もゲームの時間で進めるため、ゲームが更新中だけ呼ぶ
                SoundEventSystem::GetInstance().Update(Time::GetDeltaTime());
            }
            else
            {
                //ゲームの更新が止まっていても、エディタなどから予約した削除は反映する。
                scene->Destroy();
            }
            break;

        case EditorState::Pause:
            scene->UpdateEditorPaused(deltaTime);
            break;
        }
    }

    // Play中にこのアプリのウィンドウを操作しているときだけ、視点操作のためにカーソルを固定できるようにする。
    // ImGuiの上にマウスがある間も固定を許さないことで、Escで固定を外してImGuiを操作するとき、
    // ImGuiをクリックしたのに固定し直されてしまうのを防ぐ。
    WindowManager* cursorWindow = WindowManager::GetFocusedWindow();
    // Play中にシーンカメラを右ボタンで操作している間は、シーンカメラがカーソルの移動量で向きを変えるため、固定を外す。
    // 右ボタンを離すとFirstPersonCameraの要求で固定し直され、プレイヤーの視点操作に戻る。
    // SceneViewを操作している間も、カーソルがSceneViewの中央に閉じ込められてシーンカメラを回せなくなるため、固定しない。
    const bool canLockCursor = sceneManager.IsSimulationRunning() && cursorWindow && !debugger.IsUsingMouse() &&
        !isOperatingSceneCameraInPlay && !cursorWindow->IsSceneView();

    //カーソルロック許可を送る。実際にロックするかはCursorLock内で判定
    CursorLock::Update(canLockCursor);

    // 固定中のカーソルは見えないまま画面中央に留まっているだけなので、その位置にImGuiのウィンドウがあると、
    // 視点操作中のクリックがImGuiへ届いてしまう。固定している間はImGuiにマウスを使わせない。
    debugger.SetMouseInputEnabled(!CursorLock::IsLocked());

    //Update処理にかかった時間計測
    const float updateTimeMs = std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - updateStart).count();
    Debugger::GetInstance().RecordUpdateTime(updateTimeMs);     
}

void Game::Draw()
{
    Scene* scene = SceneManager::GetInstance().GetCurrentScene();
    mRenderPipeline.Render(scene, mWindowManagers);
}

/**
 * @details
 * - F1が押されたら、ImGuiの表示と非表示を切り替える
 * - F2が押されたら、Play中ならPauseを、Pause中ならPlayの再開を予約する。Edit中は何もしない
 * - F3が押されたら、Play中に限り、映すカメラをゲームカメラとシーンカメラで切り替える
 * - F4が押されたら、SceneViewの表示と非表示を切り替える
 */
void Game::HandleEditorShortcuts()
{
    if (DebugInput::GetKeyTrigger(VK_F1))
    {
        Debugger& debugger = Debugger::GetInstance();
        debugger.SetVisible(!debugger.IsVisible());
    }

    if (DebugInput::GetKeyTrigger(VK_F2))
    {
        // 切り替えはSceneManagerがフレームの最後にまとめて反映する。
        // Edit中にPlayを始めると、Stopで戻る先の記録を作り直すことになるため、F2はPlayとPauseの行き来だけに限る。
        SceneManager& sceneManager = SceneManager::GetInstance();
        if (sceneManager.IsSimulationRunning())
        {
            sceneManager.RequestPausePlayMode();
        }
        else if (sceneManager.IsPaused())
        {
            sceneManager.RequestResumePlayMode();
        }
    }

    // Edit中・Pause中はもともとシーンカメラを映しているため、F3はPlay中だけ受け付ける。
    // 切り替えたときにシーンカメラの位置は合わせ直さない。トップビューなどに一度置いた位置のまま、
    // ゲームカメラとの間を何度も行き来できるようにするため。
    if (DebugInput::GetKeyTrigger(VK_F3) && SceneManager::GetInstance().IsSimulationRunning())
    {
        Debugger& debugger = Debugger::GetInstance();
        debugger.SetSceneCameraInPlay(!debugger.IsSceneCameraInPlay());
    }

    // SceneViewはEdit・Play・Pauseのどれでも出し入れできる。Play中に出せば、プレイヤーの視点と同時にシーンカメラで見られる。
    if (DebugInput::GetKeyTrigger(VK_F4))
    {
        for (WindowManager* window : mWindowManagers)
        {
            if (window && window->IsSceneView())
            {
                window->SetVisible(!window->IsVisible());
            }
        }
    }
}

bool Game::IsSceneViewVisible() const
{
    for (const WindowManager* window : mWindowManagers)
    {
        if (window && window->IsSceneView() && window->IsVisible())
        {
            return true;
        }
    }
    return false;
}

/**
 * @details
 * - SceneViewには常にシーンカメラを、それ以外のウィンドウには、Play中はゲームカメラを、
 *   Edit中・Pause中とF3で切り替えたPlay中はシーンカメラを映すよう設定する
 * - 操作中のウィンドウがシーンカメラを映していれば、そのシーンカメラを操作を受け付けるカメラに決める
 * - 各ウィンドウのシーンカメラへ、受け付けるカメラかどうかを1回ずつ設定する
 */
void Game::UpdateViewCameras()
{
    const bool isShowingSceneCamera =
        !SceneManager::GetInstance().IsSimulationRunning() || Debugger::GetInstance().IsSceneCameraInPlay();
    WindowManager* focusedWindow = WindowManager::GetFocusedWindow();

    // シーンカメラのSceneCameraControllerを取り出す。シーンカメラが無いウィンドウではnullptrを返す。
    const auto findController = [](const WindowManager* window) -> SceneCameraController*
    {
        CameraComponent* sceneCamera = window->GetSceneCamera();
        if (!sceneCamera || !sceneCamera->GetOwner())
        {
            return nullptr;
        }
        return sceneCamera->GetOwner()->GetComponent<SceneCameraController>();
    };

    for (WindowManager* window : mWindowManagers)
    {
        if (window)
        {
            // SceneViewは、Play中にプレイヤーの視点を映すGameViewと並べて、シーンカメラで様子を見るためのウィンドウなので、状態によらずシーンカメラを映す。
            window->SetShowingSceneCamera(window->IsSceneView() || isShowingSceneCamera);
        }
    }

    // Play中はシーンカメラのWASDがプレイヤーの移動と重なるため、映していない間は動かさない。
    // F3でシーンカメラを映している間は、右ボタンを押している間だけUpdateでゲームの操作を止めており、
    // SceneViewを操作している間はゲームの操作を止めているため、シーンカメラに操作を渡してもプレイヤーと同時には動かない。
    // 右ボタンの判定はGetAsyncKeyStateで他のアプリの操作も拾うため、このアプリのウィンドウを操作しているときに限る。
    SceneCameraController* acceptingController = nullptr;
    if (focusedWindow && focusedWindow->IsShowingSceneCamera())
    {
        acceptingController = findController(focusedWindow);
    }

    // GameViewとSceneViewは同じシーンカメラを共有している（Scene::BindCameraWindow）。
    // 止めてから許可し直す順にすると、SetAcceptInput(false)が回転中の状態を毎フレーム消し、
    // 右ボタンでの回転が毎フレーム回し始めに戻って向きが変わらなくなる。そのため、受け付けるかを先に決め、各カメラへ1回で設定する。
    for (WindowManager* window : mWindowManagers)
    {
        if (!window)
        {
            continue;
        }

        if (SceneCameraController* controller = findController(window))
        {
            controller->SetAcceptInput(controller == acceptingController);
        }
    }
}

/**
 * @details
 * - ゲームカメラとシーンカメラの両方を持つウィンドウだけを対象にする
 * - シーンカメラのSceneCameraControllerで、ゲームカメラのワールド行列と同じ位置・向きへ移動させる
 */
void Game::MatchSceneCameraToGameCamera()
{
    for (WindowManager* window : mWindowManagers)
    {
        if (!window)
        {
            continue;
        }

        CameraComponent* gameCamera = window->GetGameCamera();
        CameraComponent* sceneCamera = window->GetSceneCamera();
        if (!gameCamera || !sceneCamera || !gameCamera->GetOwner() || !sceneCamera->GetOwner())
        {
            continue;
        }

        Transform* gameCameraTransform = gameCamera->GetOwner()->GetTransform();
        SceneCameraController* controller = sceneCamera->GetOwner()->GetComponent<SceneCameraController>();
        if (gameCameraTransform && controller)
        {
            controller->MatchView(gameCameraTransform->GetWorldMatrix());
        }
    }
}

/**
 * @brief 処理済みのフレームの入力を次のマップへ渡さず、シーン切り替えも描画後に適用する
 * @details
 * - 予約されていた入力先の切り替え（プレイヤー操作とUI操作など）を反映する
 * - 予約されていたシーンの切り替えと、Edit・Play・Pauseの切り替えを反映する
 * - PlayからPauseへ切り替わり、それまでF3でもSceneViewでもシーンカメラを映していなかった場合は、シーンカメラをゲームカメラの位置・向きへ合わせる
 * - Playを抜けた場合は、F3によるシーンカメラへの切り替えを戻す
 */
void Game::EndFrame()
{
    // フレームの途中で入力先を切り替えると、同じキー入力が切り替え後の操作にも伝わってしまう。
    // 例えば、ポーズ画面の「続ける」を決定したキーが、そのままプレイヤーの操作として読まれてしまう。そのため、フレームの最後で切り替える。
    InputAction::ApplyPendingActionMap();

    SceneManager& sceneManager = SceneManager::GetInstance();
    const EditorState previousState = sceneManager.GetEditorState();
    sceneManager.ApplyPendingChanges();  //シーン変更とEdit・Play・Pause切替をフレーム末尾で適用する

    // Pauseに入った直後は、プレイヤーが見ていたものをそのまま調べられるよう、シーンカメラをプレイヤーの視点から始める。
    // F2でもImGuiのPauseボタンでも同じ動きになるよう、要求した場所ではなく切り替えを反映した後で合わせる。
    if (previousState == EditorState::Play && !sceneManager.IsSimulationRunning())
    {
        Debugger& debugger = Debugger::GetInstance();

        // F3やSceneViewでシーンカメラを映したままPauseに入った場合は、見ていた位置のまま調べられるよう、
        // プレイヤーの視点へ移さずシーンカメラの位置を保つ。
        if (sceneManager.IsPaused() && !debugger.IsSceneCameraInPlay() && !IsSceneViewVisible())
        {
            MatchSceneCameraToGameCamera();
        }

        // Playへ戻したときはプレイヤーの視点から再開する決まりのため、F3の切り替えはPlayを抜けるたびに戻す。
        // 戻さないと、再開した直後もプレイヤーの視点ではなくシーンカメラが映ったままになる。
        debugger.SetSceneCameraInPlay(false);
    }
}

Game::~Game()
{
	// カーソルを固定・非表示にしたまま終わると、終了後もカーソルが使えないため、元の状態へ戻す。
	CursorLock::Release();
	DebugInput::Release();
    mInputSystem.Uninit();

}
