#include "Game.h"
#include "DebugInput.h"
#include "SceneManager.h"
#include "Debugger.h"
#include "CameraComponent.h"
#include "GameObject.h"
#include "Asset/AssetRegistry.h"
#include "DebugDraw.h"
#include "InputAction.h"
#include "SceneCameraController.h"
#include "SoundEventSystem.h"
#include "SoundDataBase.h"
#include "Render/Light/LightManager.h"
#include "ShadowRenderer.h"
#include <chrono>
Game::Game(std::vector<WindowManager*> _windowManagers)
{
    AssetRegistry::GetInstance().Initialize("assets");
    SoundDataBase::GetInstance().Initialize();
    SceneManager::GetInstance().SetWindowManager(_windowManagers);

    SceneManager::GetInstance().RequestChangeScene(TEST);  //タイトルシーンから開始する
    SceneManager::GetInstance().ApplyPendingSceneChange();  //最初のみ即時反映

	DebugInput::Create();
    inputSystem.Init();

    windowManagers = _windowManagers;
}

void Game::Update()
{
    // フォーカスされているエンジンウィンドウの種類を入力先として使う。
    // ImGuiの分離ウィンドウなどがフォーカス中の場合は直前の種類を維持する。
    WindowManager* focusedWindow = WindowManager::GetFocusedWindow();

    if (focusedWindow)
    {
        activeInputWindow = focusedWindow;
    }

    if (!activeInputWindow && !windowManagers.empty())
    {
        activeInputWindow = windowManagers.front();
    }

    if (activeInputWindow)
    {
        activeWindowType = activeInputWindow->GetWindowType();
    }

    const bool isGameWindowActive = activeWindowType == WindowType::Game;
    const bool isSceneWindowActive = activeWindowType == WindowType::Scene;

    InputAction::SetEnabled(isGameWindowActive);
    DebugInput::SetEnabled(isSceneWindowActive);

    GameObject* activeSceneCameraObject = nullptr;
    if (isSceneWindowActive &&
        activeInputWindow &&
        activeInputWindow->GetTargetCamera())
    {
        activeSceneCameraObject = activeInputWindow->GetTargetCamera()->GetOwner();
    }

    // SceneCameraControllerは、アクティブなSceneウィンドウに
    // 割り当てられたカメラだけ入力を受け取る
    for (WindowManager* window : windowManagers)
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
    inputSystem.Update();

   


    const auto frameStart = std::chrono::steady_clock::now();

    //前回のUpdate開始から今回のUpdate開始までの経過時間
    float deltaTime =std::chrono::duration<float>(frameStart - previousFrameTime).count();

    previousFrameTime = frameStart;

    //ブレークポイントやウィンドウ移動などで、
    // 極端に大きい値になるのを防ぐ
    deltaTime = (std::min)(deltaTime, 0.1f);

    // 指定時間表示するデバッグ線の残り時間を更新する。
    // Scene更新より先に行い、このフレームで新しく追加された線は必ず一度描画する。
    DebugDraw::Update(deltaTime);

    Debugger::GetInstance().RecordFrameStart();

    const auto updateStart = std::chrono::steady_clock::now();

    SceneManager::GetInstance().GetCurrentScene()->Update(deltaTime);

    //サウンドイベント更新
    SoundEventSystem::GetInstance().Update(deltaTime);

    const float updateTimeMs = std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - updateStart).count();
    Debugger::GetInstance().RecordUpdateTime(updateTimeMs);     //Update処理にかかった時間を送る
}

void Game::Draw()
{
    const auto drawStart = std::chrono::steady_clock::now();    //Drawが始まった時間を取得

    Scene* scene = SceneManager::GetInstance().GetCurrentScene();

	//影とライトデータの構築は、すべてのウィンドウで共通のフレーム結果を使用するため、ここで一度だけ行う。
    {
        // ライト情報とShadow対象Lightは、複数Windowで同じフレーム結果を共有する。
        ShadowLightConstants shadowLight{};
        const LightConstantBuffer lightBuffer = LightManager::GetInstance().BuildLightBuffer(&shadowLight);

        // ShadowMapはWindowごとではなく、共有Deviceに対してフレームごとに一度だけ生成する。
        if (ShadowRenderer* shadowRenderer = Renderer::GetShadowRenderer())
        {
            if (shadowRenderer->Begin(shadowLight))
            {
                if (scene)
                {
                    scene->DrawShadow(*shadowRenderer);
                }

                shadowRenderer->End();
            }
        }
    }
  

    //ImGuiを表示するウィンドウを探す
    WindowManager* debugWindow = nullptr;
    const HWND foregroundWindow = GetForegroundWindow();    //現在ユーザーが操作しているWindowsウィンドウ

    //それぞれのHWNDと現在フォーカスされているHWNDを比較し、一致したウィンドウが、今回ImGuiを操作するdebugWindowになる
    for (WindowManager* window : windowManagers)
    {
        if (window && window->GetWindowHandle() == foregroundWindow)
        {
            debugWindow = window;
            break;
        }
    }

    //ImGuiの分離ウィンドウを操作している場合
    if (!debugWindow)
    {
        const HWND activeWindow = Debugger::GetInstance().GetActiveWindow();
        for (WindowManager* window : windowManagers)
        {
            //直前までImGuiを表示していたエンジンウィンドウを維持
            if (window && window->GetWindowHandle() == activeWindow)
            {
                debugWindow = window;
                break;
            }
        }
    }



    //どのウィンドウも選べなかった場合
    if (!debugWindow && !windowManagers.empty())
    {
        //最初のウィンドウをImGuiの表示先にする
        debugWindow = windowManagers.front();
    }

    for (auto& w : windowManagers)
    {
        auto& renderer = w->GetRenderer();

        renderer.DrawStart();

        //カメラの行列を各ウィンドウにセット
        if (w->GetTargetCamera())
        {
            w->GetTargetCamera()->SetCamera(&renderer);
        }

        const bool drawDebugger = (w == debugWindow);
        if (drawDebugger)
        {
            Debugger::GetInstance().SetActiveWindow(w->GetWindowHandle());
            Debugger::GetInstance().BeginFrame(&renderer);
        }

        //描画処理
        if (scene)
        {
            //同じフレームに生成したライト情報を各Windowへ転送する。
            renderer.SetLightData(lightBuffer);
           

           //3Dオブジェクト描画
            {

                scene->DrawWorld(&renderer);
                scene->DrawDebug(&renderer);    //コンポーネントのデバッグ描画
            }
           

            // シーン画像を加工してバックバッファへ描画
            renderer.ApplyPostProcess();

            // デバッグ表示を加工後の画面へ重ねる
            renderer.BeginOverlayPass();

            //Physicsなどが予約した一時的なデバッグ線をまとめて描画する。
            DebugDraw::DrawDebugPrimitive(&renderer);

           //UI描画
            renderer.BeginUIPass();
            scene->DrawUI(&renderer);
            
            

        }

        if (drawDebugger)
        {
            Debugger::GetInstance().EndFrame();
        }
        renderer.DrawEnd();
    }

    // すべてのウィンドウが同じデバッグ線を描画し終えてから,このフレームに登録された線を破棄する。

    DebugDraw::Clear();

    const float drawTimeMs = std::chrono::duration<float, std::milli>( std::chrono::steady_clock::now() - drawStart).count();   //Draw処理にかかった時間を取得
    Debugger::GetInstance().RecordDrawTime(drawTimeMs);      //Draw処理にかかった時間を送る
}

void Game::EndFrame()
{
    SceneManager::GetInstance().ApplyPendingSceneChange();  //シーン変更依頼があった時に処理する
}

Game::~Game()
{
	DebugInput::Release();
    inputSystem.Uninit();

}
