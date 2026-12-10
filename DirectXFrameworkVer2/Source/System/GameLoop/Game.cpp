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
 * - Play中で、ImGuiが文字入力やマウスを使っていないときだけ、ゲームの操作を受け付けるようにする
 * - Debugビルドでは、F1・F2などのエディタ操作をどの状態でも受け付けるようにする
 * - 入力を更新し、F1・F2のショートカットを処理する
 * - Edit・Play・Pauseに合わせて、映すカメラとシーンカメラの操作の可否を決める
 * - 前回のUpdateからの経過時間を求め、Edit・Play・Pauseに応じてシーンの更新関数を呼び分ける
 * - Play中にこのアプリのウィンドウを操作していて、ImGuiがマウスを使っていないときだけ、マウスカーソルを画面に固定する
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
    InputAction::SetEnabled(sceneManager.IsSimulationRunning() && !isImGuiUsingInput);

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
    const bool canLockCursor = sceneManager.IsSimulationRunning() && cursorWindow && !debugger.IsUsingMouse();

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
}

/**
 * @details
 * - Play中はゲームカメラを、Edit中・Pause中はシーンカメラを映すよう、各ウィンドウへ設定する
 * - シーンカメラを映していて、そのウィンドウを操作しているときだけ、シーンカメラが操作を受け付けるようにする
 */
void Game::UpdateViewCameras()
{
    const bool isShowingSceneCamera = !SceneManager::GetInstance().IsSimulationRunning();
    WindowManager* focusedWindow = WindowManager::GetFocusedWindow();

    for (WindowManager* window : mWindowManagers)
    {
        if (!window)
        {
            continue;
        }

        window->SetShowingSceneCamera(isShowingSceneCamera);

        CameraComponent* sceneCamera = window->GetSceneCamera();
        if (!sceneCamera || !sceneCamera->GetOwner())
        {
            continue;
        }

        SceneCameraController* controller = sceneCamera->GetOwner()->GetComponent<SceneCameraController>();
        if (!controller)
        {
            continue;
        }

        // Play中はシーンカメラのWASDがプレイヤーの移動と重なるため、映していない間は動かさない。
        // 右ボタンの判定はGetAsyncKeyStateで他のアプリの操作も拾うため、このウィンドウを操作しているときに限る。
        controller->SetAcceptInput(window->IsShowingSceneCamera() && window == focusedWindow);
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
 * - PlayからPauseへ切り替わった場合は、シーンカメラをゲームカメラの位置・向きへ合わせる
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
    if (previousState == EditorState::Play && sceneManager.IsPaused())
    {
        MatchSceneCameraToGameCamera();
    }
}

Game::~Game()
{
	// カーソルを固定・非表示にしたまま終わると、終了後もカーソルが使えないため、元の状態へ戻す。
	CursorLock::Release();
	DebugInput::Release();
    mInputSystem.Uninit();

}
