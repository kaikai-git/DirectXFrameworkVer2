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
#include <chrono>
Game::Game(std::vector<WindowManager*> windowManagers)
{
    AssetRegistry::GetInstance().Init("assets");
    SoundDataBase::GetInstance().Init();
    SceneManager::GetInstance().SetWindowManager(windowManagers);

#ifdef _DEBUG
    // Debugはエディターで編集することの多いステージを開く。
    // Editで始まるため、ロード画面付きの要求でも同期で読み込まれる。
    SceneManager::GetInstance().RequestChangeSceneWithLoading(SceneName::AlphaScene);
#else
    // Releaseはプレイヤーが遊ぶ流れどおりタイトルから始める。
    // ゲームオーバーやクリアからタイトルへ戻るときと同じく、ロード画面を挟まずに切り替える。
    // 重いステージの読み込みは、タイトルのスタートボタンからロード画面付きで行う。
    SceneManager::GetInstance().RequestChangeScene(SceneName::Title);
#endif
    SceneManager::GetInstance().ApplyPendingChanges();  //最初のみ即時反映

	DebugInput::Create();
    mInputSystem.Init();

    mWindowManagers = windowManagers;
}

/** @brief エディタ状態で更新を振り分け、Play中は非スケール更新で受けたポーズ要求をゲーム更新の前に反映する */
void Game::Update()
{
    // フォーカスされているエンジンウィンドウの種類を入力先として使う。
    // ImGuiの分離ウィンドウなどがフォーカス中の場合は直前の種類を維持する。
    WindowManager* focusedWindow = WindowManager::GetFocusedWindow();

    if (focusedWindow)
    {
        mActiveInputWindow = focusedWindow;
    }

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

    InputAction::SetEnabled(isGameWindowActive && SceneManager::GetInstance().IsSimulationRunning());
    DebugInput::SetEnabled(isSceneWindowActive);

    GameObject* activeSceneCameraObject = nullptr;
    if (isSceneWindowActive &&
        mActiveInputWindow &&
        mActiveInputWindow->GetTargetCamera())
    {
        activeSceneCameraObject = mActiveInputWindow->GetTargetCamera()->GetOwner();
    }

    // SceneCameraControllerは、アクティブなSceneウィンドウに
    // 割り当てられたカメラだけ入力を受け取る
    for (WindowManager* window : mWindowManagers)
    {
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

        sceneCamera->SetAcceptInput(cameraObject == activeSceneCameraObject);
    }

    //入力更新
    DebugInput::Update();       //デバッグ用簡易入力
    mInputSystem.Update();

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
            Time::BeginFrame(deltaTime);
            scene->UpdateUnscaled();
            if (Time::GetDeltaTime() > 0.0f)
            {
                scene->UpdateRuntime();
                SoundEventSystem::GetInstance().Update(Time::GetDeltaTime());
            }
            else
            {
                // ゲームの更新が止まっていても、エディタなどから予約した削除は反映する。
                scene->Destroy();
            }
            break;
        case EditorState::Pause:
            scene->UpdatePaused(deltaTime);
            break;
        }
    }

    WindowManager* cursorWindow = WindowManager::GetFocusedWindow();
    const bool canLockCursor = sceneManager.IsSimulationRunning() && cursorWindow &&
        cursorWindow->GetWindowType() == WindowType::Game;
    CursorLock::Update(canLockCursor);

    const float updateTimeMs = std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - updateStart).count();
    Debugger::GetInstance().RecordUpdateTime(updateTimeMs);     //Update処理にかかった時間を送る
}

void Game::Draw()
{
    Scene* scene = SceneManager::GetInstance().GetCurrentScene();
    mRenderPipeline.Render(scene, mWindowManagers);
}

/** @brief 処理済みのフレームの入力を次のマップへ渡さず、シーン切り替えも描画後に適用する */
void Game::EndFrame()
{
    InputAction::ApplyPendingActionMap();
    SceneManager::GetInstance().ApplyPendingChanges();  //シーン変更とEdit・Play・Pause切替をフレーム末尾で適用する
}

Game::~Game()
{
	CursorLock::Release();
	DebugInput::Release();
    mInputSystem.Uninit();

}
