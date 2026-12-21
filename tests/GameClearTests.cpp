#include "../DirectXFrameworkVer2/Source/Component/GameFlow/GameClearManager.h"
#include "../DirectXFrameworkVer2/Source/Component/GameFlow/GameOverManager.h"
#include "../DirectXFrameworkVer2/Source/Component/UI/FadeBehaviour.h"
#include "Source/Component/UI/Image.h"
#include "../DirectXFrameworkVer2/Source/Component/UI/UIText.h"
#include "BoxCollider.h"
#include "CapsuleCollider.h"
#include "Player/PlayerMover.h"
#include "Player/PlayerCapture.h"
#include "Camera/FirstPersonCamera.h"
#include "Camera/CameraAnimation.h"
#include "Transform.h"
#include "ComponentFactory.h"
#include "InputAction.h"
#include "SceneManager.h"
#include "Renderer.h"
#include "Asset/AssetRegistry.h"
#include "TestSupport.h"
#include <filesystem>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include "RuntimeTestSupport.h"

namespace
{
    bool decisionHeld = false;
    bool decisionTriggered = false;

    bool Near(float a, float b) { return std::fabs(a - b) < 0.0001f; }

    /**
     * @brief 実際の参照解決とライフサイクルで検証するため、空シーンに所有権を渡す
     * @param scene テスト用シーン
     * @param space ゲームオブジェクトの座標空間
     * @return 登録したオブジェクト
     */
    GameObject* AddObject(Scene& scene, GameObjectSpace space = GameObjectSpace::World)
    {
        auto object = std::make_unique<GameObject>(space);
        GameObject* result = object.get();
        scene.Instantiate(std::move(object));
        return result;
    }
}

// OS入力だけを置き換え、実際のCollider・FadeBehaviour・SceneManagerを検証する。
// PlayerDetectorはGetCurrentActionMapで操作中のマップを読むため、切り替え先は本物と同じ静的メンバへ保存する。
ActionMap InputAction::sCurrentActionMap = ActionMap::Player;
bool InputAction::sIsEnabled = true;
void InputAction::Init(InputSystem*) {}
void InputAction::Bind(Action, const Binding&) {}
void InputAction::ChangeActionMap(ActionMap map) { sCurrentActionMap = map; }
bool InputAction::Triggered(Action action) { return sIsEnabled && action == Action::Decide && decisionTriggered; }
bool InputAction::Pressed(Action action) { return sIsEnabled && action == Action::Decide && decisionHeld; }
bool InputAction::Released(Action) { return false; }
float InputAction::GetAxis(Action) { return 0.0f; }
DirectX::XMFLOAT2 InputAction::GetVector2(Action) { return {0.0f, 0.0f}; }

/**
 * @brief 指定Colliderの接触・暗転完了・Pause・決定入力・遅延シーン遷移を実装本体で検証する
 * @return すべての検証が成功した場合は0、失敗した場合は1
 */
int main()
{
    SceneManager& manager = SceneManager::GetInstance();
    const std::filesystem::path projectDirectory = std::filesystem::current_path();
    try
    {
        Require(SUCCEEDED(Renderer::InitDevice()), "D3D device initialization");
        ComponentFactory::RegisterComponents();
        AssetRegistry::GetInstance().Init((projectDirectory / "assets").string());
        const std::filesystem::path fixture = projectDirectory.parent_path() / "x64" / "GameClearTests" / "fixture";
        std::filesystem::create_directories(fixture);
        // 本番JSONに依存しない空シーンを生成し、UI生成時は実際のShaderを参照する。
        std::filesystem::current_path(fixture);
        manager.RequestChangeScene(SceneName::DebugScene);
        manager.ApplyPendingChanges();
        std::filesystem::current_path(projectDirectory);
        Scene* scene = manager.GetCurrentScene();
        Require(scene && scene->GetRawCurrentSceneGameObjects().empty(), "Empty fixture scene");

        GameObject* player = AddObject(*scene);
        CapsuleCollider* playerCapsule = player->AddComponent<CapsuleCollider>();
        playerCapsule->SetRadius(1.0f);
        playerCapsule->SetHeight(4.0f);
        PlayerMover* mover = player->AddComponent<PlayerMover>();
        GameObject* cameraObject = AddObject(*scene);
        cameraObject->GetComponent<Transform>()->SetParent(player->GetComponent<Transform>(), false);
        FirstPersonCamera* camera = cameraObject->AddComponent<FirstPersonCamera>();
        GameObject* goal = AddObject(*scene);
        BoxCollider* goalBox = goal->AddComponent<BoxCollider>();
        goalBox->SetSize(2.0f, 8.0f, 2.0f);
        Transform* goalTransform = goal->GetComponent<Transform>();
        goalTransform->SetWorldPosition({10.0f, 0.0f, 0.0f});
        // 足元など別の接触が存在しても、選択されたゴールだけでクリアを判定する。
        AddObject(*scene)->AddComponent<BoxCollider>()->SetSize(2.0f, 8.0f, 2.0f);
        GameObject* panel = AddObject(*scene, GameObjectSpace::UI);
        Image* image = panel->AddComponent<Image>();
        image->SetImage("default");
        FadeBehaviour* fade = panel->AddComponent<FadeBehaviour>();
        GameObject* titleObject = AddObject(*scene, GameObjectSpace::UI);
        UIText* title = titleObject->AddComponent<UIText>();
        GameObject* canvas = AddObject(*scene, GameObjectSpace::UI);
        const std::string canvasUUID = canvas->GetUUID();
        GameOverManager* gameOver = canvas->AddComponent<GameOverManager>();
        GameClearManager* clear = dynamic_cast<GameClearManager*>(ComponentFactory::CreateComponent("GameClearManager", canvas));
        Require(clear != nullptr, "GameClearManager factory registration");
        nlohmann::json properties = {{"PlayerObject", player->GetUUID()},
            {"ClearColliderObject", goal->GetUUID()}, {"FadeObject", panel->GetUUID()},
            {"GameClearTitleObject", titleObject->GetUUID()}, {"FadeOutDuration", 0.6f}, {"ContactMargin", 0.06f}};
        clear->LoadComponent(properties);
        Require(clear->SaveComponent().at("ClearColliderObject") == goal->GetUUID(), "Goal reference serialization");
        scene->StartEditor();
        const nlohmann::json snapshot = scene->SerializeScene();
        manager.RequestEnterPlayMode();
        manager.ApplyPendingChanges();
        Require(!title->IsEnabled() && title->GetText() == "GameClear", "Clear title initially hidden");
        // 起動時の初期化で、前のRuntimeから手動要求を持ち越さないことを確認する。
        clear->RequestGameClear();
        clear->StartRuntime();
        StepRuntime(clear, 1.0f);
        StepRuntime(fade, 1.0f);
        Require(Near(image->GetColor().w, 0.0f), "Unrelated contact does not clear");

        goalTransform->SetWorldPosition({2.05f, 0.0f, 0.0f});
        goalBox->SetEnabled(false);
        StepRuntime(clear, 1.0f);
        StepRuntime(fade, 1.0f);
        Require(Near(image->GetColor().w, 0.0f), "Disabled goal does not clear");
        goalBox->SetEnabled(true);
        properties["ContactMargin"] = 0.0f;
        clear->LoadComponent(properties);
        StepRuntime(clear, 1.0f);
        StepRuntime(fade, 1.0f);
        Require(Near(image->GetColor().w, 0.0f), "No overlap without skin margin");
        properties["ContactMargin"] = 0.06f;
        clear->LoadComponent(properties);

        /**
         * @brief 表示先の不備でクリアを受理できない場合、先に操作を止めないことを確認する
         * @param message 検証が失敗した場合の説明
         */
        const auto requireRejectedClear = [&](const char* message)
        {
            StepRuntime(clear, 1.0f / 60.0f);
            StepRuntime(fade, 1.0f);
            Require(Near(image->GetColor().w, 0.0f) && !title->IsEnabled()
                && mover->IsEnabled() && camera->IsEnabled() && gameOver->IsEnabled()
                && InputAction::GetCurrentActionMap() == ActionMap::Player, message);
        };
        properties["FadeObject"] = "";
        clear->LoadComponent(properties);
        requireRejectedClear("Missing fade leaves controls enabled");
        properties["FadeObject"] = panel->GetUUID();
        clear->LoadComponent(properties);
        fade->SetEnabled(false);
        requireRejectedClear("Disabled fade leaves controls enabled");
        fade->SetEnabled(true);
        panel->SetActive(false);
        requireRejectedClear("Inactive fade object leaves controls enabled");
        panel->SetActive(true);
        properties["GameClearTitleObject"] = "";
        clear->LoadComponent(properties);
        requireRejectedClear("Missing title leaves controls enabled");
        properties["GameClearTitleObject"] = titleObject->GetUUID();
        clear->LoadComponent(properties);
        titleObject->SetActive(false);
        requireRejectedClear("Inactive title object leaves controls enabled");
        titleObject->SetActive(true);

        // 死亡判定そのものを検証し、死亡による操作停止をクリア成立と取り違えないようにする。
        PlayerCapture* capture = player->AddComponent<PlayerCapture>();
        capture->OnCaptured(*GameObject::Instantiate("Captor"));
        StepRuntime(clear, 1.0f / 60.0f);
        StepRuntime(fade, 1.0f);
        Require(Near(image->GetColor().w, 0.0f) && !title->IsEnabled() && gameOver->IsEnabled()
            && InputAction::GetCurrentActionMap() == ActionMap::Player, "Dead player cannot clear on contact");
        player->RemoveComponent(capture);
        mover->SetEnabled(true);
        camera->SetEnabled(true);
        CameraAnimation* animation = cameraObject->AddComponent<CameraAnimation>();

        StepRuntime(clear->GetOwner(), 0.0f);
        Require(InputAction::GetCurrentActionMap() == ActionMap::Player && mover->IsEnabled(),
            "Goal contact must wait for a positive simulation step");
        StepRuntime(clear, 1.0f / 60.0f);
        Require(InputAction::GetCurrentActionMap() == ActionMap::UI && !gameOver->IsEnabled() && !mover->IsEnabled() && !camera->IsEnabled() && !animation->IsEnabled(),
            "Accepted clear stops movement and camera and excludes GameOver");
        decisionHeld = decisionTriggered = true;
        StepRuntime(fade, 0.3f);
        StepRuntime(clear, 0.3f);
        Require(Near(image->GetColor().w, 0.5f) && !title->IsEnabled(), "Text hidden during actual fade");
        manager.ApplyPendingChanges();
        Require(manager.GetCurrentSceneName() == SceneName::DebugScene, "Decision during fade must not transition");

        manager.RequestPausePlayMode();
        manager.ApplyPendingChanges();
        scene->UpdateEditorPaused(10.0f);
        Require(Near(image->GetColor().w, 0.5f) && !title->IsEnabled(), "Pause freezes clear fade");
        manager.RequestResumePlayMode();
        manager.ApplyPendingChanges();
        InputAction::SetEnabled(true);
        StepRuntime(fade, 0.31f);
        Require(Near(image->GetColor().w, 1.0f) && title->IsEnabled(), "Resume completes fade before showing text");
        StepRuntime(clear, 1.0f / 60.0f);
        manager.ApplyPendingChanges();
        Require(manager.GetCurrentSceneName() == SceneName::DebugScene, "Held decision cannot skip clear title");
        decisionHeld = decisionTriggered = false;
        StepRuntime(clear, 1.0f / 60.0f);
        decisionHeld = decisionTriggered = true;
        StepRuntime(clear, 1.0f / 60.0f);
        Require(manager.GetCurrentSceneName() == SceneName::DebugScene, "Title transition is deferred");
        std::filesystem::current_path(fixture);
        manager.ApplyPendingChanges();
        Require(manager.GetCurrentSceneName() == SceneName::Title, "Fresh decision returns to Title");

        // タイトルへ遷移してもStopはPlay開始前の参照・設定・文字表示状態を復元する。
        std::filesystem::current_path(projectDirectory);
        manager.RequestStopPlayMode();
        manager.ApplyPendingChanges();
        Require(manager.IsEditMode() && manager.GetCurrentSceneName() == SceneName::DebugScene, "Stop restores original scene");
        Require(manager.GetCurrentScene()->SerializeScene() == snapshot, "Stop restores clear scene snapshot");

        // ゴール未設定でもGUI要求で同じ演出へ進み、EditやPauseからは開始しない。
        scene = manager.GetCurrentScene();
        clear = scene->FindGameObjectByUUID(canvasUUID)->GetComponent<GameClearManager>();
        properties["ClearColliderObject"] = "";
        clear->LoadComponent(properties);
        clear->RequestGameClear();
        manager.RequestEnterPlayMode();
        manager.ApplyPendingChanges();
        fade = scene->FindGameObjectByUUID(properties.at("FadeObject").get<std::string>())->GetComponent<FadeBehaviour>();
        image = fade->GetOwner()->GetComponent<Image>();
        title = scene->FindGameObjectByUUID(properties.at("GameClearTitleObject").get<std::string>())->GetComponent<UIText>();
        StepRuntime(clear, 1.0f / 60.0f);
        StepRuntime(fade, 1.0f);
        Require(Near(image->GetColor().w, 0.0f), "Edit request is ignored");
        manager.RequestPausePlayMode();
        manager.ApplyPendingChanges();
        clear->RequestGameClear();
        manager.RequestResumePlayMode();
        manager.ApplyPendingChanges();
        StepRuntime(clear, 1.0f / 60.0f);
        StepRuntime(fade, 1.0f);
        Require(Near(image->GetColor().w, 0.0f), "Paused request is ignored");
        clear->RequestGameClear();
        Require(Near(image->GetColor().w, 0.0f) && !title->IsEnabled(), "GUI clear is deferred to Runtime");
        StepRuntime(clear->GetOwner(), 0.0f);
        StepRuntime(fade, 0.3f);
        Require(Near(image->GetColor().w, 0.0f), "A zero-time frame leaves the GUI request queued");
        StepRuntime(clear, 1.0f / 60.0f);
        StepRuntime(fade, 0.3f);
        clear->RequestGameClear();
        StepRuntime(clear, 1.0f / 60.0f);
        StepRuntime(fade, 0.31f);
        Require(Near(image->GetColor().w, 1.0f) && title->IsEnabled(), "GUI clear without goal and duplicate requests");
        manager.Uninit();
        Renderer::UninitDevice();
        std::filesystem::current_path(projectDirectory);
        std::cout << "PASS: runtime initialization, fade/title guards, dead player, control shutdown, selected collider, skin margin, fade completion, Pause/Resume, decision guard, Title transition, Snapshot, GUI clear\n";
        return 0;
    }
    catch (const std::exception& error)
    {
        manager.Uninit();
        Renderer::UninitDevice();
        std::filesystem::current_path(projectDirectory);
        std::cerr << "FAIL: " << error.what() << '\n';
        return 1;
    }
}
