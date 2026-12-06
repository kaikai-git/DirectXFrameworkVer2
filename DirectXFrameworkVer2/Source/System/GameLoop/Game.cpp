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
 * - ユーザーが今操作しているウィンドウから、入力を受け付けるウィンドウを決める
 * - GameViewならゲームの操作を、SceneViewならエディタのカメラ操作を受け付けるよう切り替える
 * - 複数のSceneViewのうち、入力を受け付けるウィンドウのカメラだけを動かせるようにする
 * - 入力を更新し、前回のUpdateからの経過時間を求める
 * - Edit・Play・Pauseに応じて、シーンの更新関数を呼び分ける
 * - Play中にGameViewを操作しているときだけ、マウスカーソルを画面に固定する
 * - Updateにかかった時間を、エディタの負荷表示へ送る
 */
void Game::Update()
{
    // フォーカスされているウィンドウの種類を入力先として使う。
    // ImGuiの分離ウィンドウなどがフォーカス中の場合は直前の種類を維持する。
    WindowManager* focusedWindow = WindowManager::GetFocusedWindow();

    if (focusedWindow)
    {
        mActiveInputWindow = focusedWindow;
    }

    // 起動直後など、まだ一度もエンジンのウィンドウにフォーカスが来ていない場合は、
    // 最初に作られたウィンドウ（GameView）を入力先とする。
    if (!mActiveInputWindow && !mWindowManagers.empty())
    {
        mActiveInputWindow = mWindowManagers.front();
    }

    if (mActiveInputWindow)
    {
        mActiveWindowType = mActiveInputWindow->GetWindowType();
    }

    const bool isGameWindowActive = mActiveWindowType == WindowType::Game;
    const bool isSceneWindowActive = mActiveWindowType == WindowType::Scene;

    // SceneViewで編集している間のキー入力で、プレイヤーが動いたりアイテムを使ったりしないようにするため
    // ゲームの操作は、Play中にGameViewを操作しているときだけ受け付ける。
    InputAction::SetEnabled(isGameWindowActive && SceneManager::GetInstance().IsSimulationRunning());

    // 反対に、エディタのカメラ操作などのデバッグ用入力は、SceneViewを操作しているときだけ受け付ける。
    DebugInput::SetEnabled(isSceneWindowActive);

   //現状フォーカス状態のSceneViewが映しているカメラのGameObjectを探す
    GameObject* activeSceneCameraObject = nullptr;
    if (isSceneWindowActive &&
        mActiveInputWindow &&
        mActiveInputWindow->GetTargetCamera())
    {
        activeSceneCameraObject = mActiveInputWindow->GetTargetCamera()->GetOwner();
    }

    // SceneCameraControllerは、フォーカス状態のSceneウィンドウに割り当てられたカメラだけ入力を受け取る
    // SceneViewが複数あると、1回のキー入力で全部のカメラが一緒に動いてしまうため、操作中のウィンドウのカメラ以外は入力を止める。
    for (WindowManager* window : mWindowManagers)
    {
        //シーンウィンドウに3D空間を映すカメラが無ければ、そのウィンどうは処理しない
        if (!window || !window->GetTargetCamera())
        {
            continue;
        }

        GameObject* cameraObject = window->GetTargetCamera()->GetOwner();
        if (!cameraObject)
        {
            continue;
        }

        SceneCameraController* sceneCamera =cameraObject->GetComponent<SceneCameraController>();
        if (!sceneCamera)
        {
            continue;
        }

        //フォーカス状態のシーンのカメラのみ操作を許可
        sceneCamera->SetAcceptInput(cameraObject == activeSceneCameraObject);
    }

    //入力更新
    // シーンの更新でこのフレームの入力を読めるよう、シーンの更新より先に行う。
    DebugInput::Update();       //デバッグ用入力更新
    mInputSystem.Update();      //ゲーム内容入力更新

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

    SceneManager& sceneManager = SceneManager::GetInstance();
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
            scene->UpdatePaused(deltaTime);
            break;
        }
    }

    // Play中にGameViewを操作しているときだけ、視点操作のためにカーソルを固定するために、
    // ロックできる条件を満たしているか判定
    WindowManager* cursorWindow = WindowManager::GetFocusedWindow();
    const bool canLockCursor = sceneManager.IsSimulationRunning() && cursorWindow &&
        cursorWindow->GetWindowType() == WindowType::Game;

    //カーソルロック許可を送る。実際にロックするかはCursorLock内で判定
    CursorLock::Update(canLockCursor);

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
 * @brief 処理済みのフレームの入力を次のマップへ渡さず、シーン切り替えも描画後に適用する
 * @details
 * - 予約されていた入力先の切り替え（プレイヤー操作とUI操作など）を反映する
 * - 予約されていたシーンの切り替えと、Edit・Play・Pauseの切り替えを反映する
 */
void Game::EndFrame()
{
    // フレームの途中で入力先を切り替えると、同じキー入力が切り替え後の操作にも伝わってしまう。
    // 例えば、ポーズ画面の「続ける」を決定したキーが、そのままプレイヤーの操作として読まれてしまう。そのため、フレームの最後で切り替える。
    InputAction::ApplyPendingActionMap();
    SceneManager::GetInstance().ApplyPendingChanges();  //シーン変更とEdit・Play・Pause切替をフレーム末尾で適用する
}

Game::~Game()
{
	// カーソルを固定・非表示にしたまま終わると、終了後もカーソルが使えないため、元の状態へ戻す。
	CursorLock::Release();
	DebugInput::Release();
    mInputSystem.Uninit();

}
