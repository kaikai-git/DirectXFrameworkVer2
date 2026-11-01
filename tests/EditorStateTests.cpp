#include "ComponentFactory.h"
#include "SceneManager.h"
#include "Transform.h"
#include "InputAction.h"
#include "DebugInput.h"
#include "SoundManager.h"
#include "SoundEventSystem.h"
#include "SoundDataBase.h"
#include "Asset/AssetRegistry.h"
#include "Component/Environment/RoofVisibilityController.h"
#include <filesystem>
#include <iostream>
#include <stdexcept>

class LifecycleProbe : public Component
{
    DECLARE_COMPONENT(LifecycleProbe)
public:
    explicit LifecycleProbe(GameObject* owner) : Component(owner) {}
    int startCount = 0;
    int editorStartCount = 0;
    int updateCount = 0;
    int editorUpdateCount = 0;
    float elapsed = 0.0f;
    int value = 7;
    void StartRuntime() override { ++startCount; }
    void StartEditor() override { ++editorStartCount; }
    void UpdateRuntime(float deltaTime) override { ++updateCount; elapsed += deltaTime; }
    void UpdateEditor(float deltaTime) override { ++editorUpdateCount; }
    nlohmann::json SaveComponent() override { return { { "Value", value } }; }
    void LoadComponent(const nlohmann::json& data) override { value = data.at("Value"); }
};

static void Require(bool condition, const char* message)
{
    if (!condition) throw std::runtime_error(message);
}

/**
 * @brief 実際のSceneManagerとComponentを使い、停止・再開・復元のライフサイクルを検証する
 * @return すべて成功した場合は0、失敗した場合は1
 */
int main()
{
    SceneManager& manager = SceneManager::GetInstance();
    const auto projectDirectory = std::filesystem::current_path();
    try
    {
        ComponentFactory::RegisterComponents();
        REGISTER_COMPONENT(LifecycleProbe)
        AssetRegistry::GetInstance().Initialize((projectDirectory / "assets").string());
        SoundDataBase::GetInstance().Initialize();
        SoundManager& sound = SoundManager::GetInstance();
        sound.SetMasterVolume(0.0f);

        // 既存SceneのJSONを変更せず、ファイルを持たない専用ディレクトリで空Sceneを生成する。
        const auto fixture = projectDirectory.parent_path() / "x64" / "EditorStateTests" / "fixture";
        std::filesystem::create_directories(fixture);
        std::filesystem::current_path(fixture);
        manager.RequestChangeScene(TITLE);
        manager.ApplyPendingChanges();
        Scene* scene = manager.GetCurrentScene();
        Require(scene && manager.IsEditMode() && !manager.IsRuntimeSession(), "Initial Edit state");
        manager.RequestPausePlayMode();
        manager.RequestResumePlayMode();
        manager.RequestStopPlayMode();
        manager.ApplyPendingChanges();
        Require(manager.IsEditMode(), "Invalid Edit requests must be ignored");

        auto object = std::make_unique<GameObject>();
        GameObject* original = object.get();
        auto* probe = original->AddComponent<LifecycleProbe>();
        scene->Instantiate(std::move(object));

        // 非表示の屋根自身は開始されないため、有効な親から参照してPlay時の表示を切り替える。
        GameObject* roof = GameObject::Instantiate("RuntimeRoof");
        roof->GetTransform()->SetParent(original->GetTransform(), false);
        roof->SetActive(false);
        const auto roofUuid = roof->GetUUID();
        auto* roofVisibility = original->AddComponent<RoofVisibilityController>();
        roofVisibility->LoadComponent({{"RoofObject", roofUuid}});
        scene->UpdateEditor(0.1f);
        const auto snapshot = scene->SerializeScene();
        const auto uuid = original->GetUUID();
        Require(probe->editorStartCount == 1 && probe->startCount == 0, "Edit lifecycle");
        Require(!roof->GetActive(), "Roof must stay hidden during editing");

        manager.RequestEnterPlayMode();
        Require(manager.IsEditMode() && probe->startCount == 0, "Play must be deferred");
        manager.ApplyPendingChanges();
        Require(manager.IsSimulationRunning() && manager.IsRuntimeSession() && !manager.IsPaused(), "Play state");
        Require(probe->startCount == 1, "Play starts components once");
        Require(roof->GetActive(), "Play must show the roof referenced by its active parent");
        scene->UpdateRuntime(0.25f);
        Require(probe->updateCount == 1 && probe->elapsed == 0.25f, "Runtime advances");
        probe->value = 99;

        sound.PlayBGM(BGM_LABEL::TITLE_A);
        sound.PlaySE(SE_LABEL::WALK, 1.0f, original);
        Require(sound.IsSEPlaying(SE_LABEL::WALK, original), "Runtime SE created");
        InputAction::SetEnabled(true);
        DebugInput::SetEnabled(true);
        manager.RequestPausePlayMode();
        Require(manager.IsSimulationRunning(), "Pause must be deferred");
        manager.ApplyPendingChanges();
        Require(manager.IsPaused() && manager.IsRuntimeSession() && !manager.IsEditMode() && !manager.IsSimulationRunning(), "Pause state");
        Require(!InputAction::GetEnabled() && DebugInput::GetEnabled(), "Game input disabled; editor input retained");
        Require(!InputAction::Triggered(DECIDE) && InputAction::GetAxis(SELECT_VERTICAL) == 0.0f, "Paused input is neutral");

        const int editorUpdates = probe->editorUpdateCount;
        // 複数フレームを経てもゲーム時間とStart回数が変わらず、編集用更新だけが動くことを確認する。
        for (int frame = 0; frame < 5; ++frame) scene->UpdatePaused(0.1f);
        Require(probe->updateCount == 1 && probe->elapsed == 0.25f && probe->startCount == 1, "Pause freezes Runtime");
        Require(probe->editorUpdateCount == editorUpdates + 5, "Pause keeps editor updates");
        Require(roof->GetActive(), "Pause must preserve the runtime roof visibility");
        auto* added = original->AddComponent<LifecycleProbe>();
        Require(added->startCount == 1 && added->editorStartCount == 0, "Paused component uses Runtime lifecycle");
        auto spawned = std::make_unique<GameObject>();
        auto* spawnedProbe = spawned->AddComponent<LifecycleProbe>();
        scene->Instantiate(std::move(spawned));
        scene->UpdatePaused(0.1f);
        Require(spawnedProbe->startCount == 1 && spawnedProbe->updateCount == 0, "Paused object initializes without updating");

        manager.RequestEnterPlayMode();
        manager.ApplyPendingChanges();
        Require(manager.IsPaused(), "EnterPlay cannot replace a paused session");
        manager.RequestResumePlayMode();
        Require(manager.IsPaused(), "Resume must be deferred");
        manager.ApplyPendingChanges();
        Require(manager.IsSimulationRunning() && manager.GetCurrentScene() == scene, "Resume retains Scene");
        Require(probe->startCount == 1 && added->startCount == 1, "Resume does not restart components");
        scene->UpdateRuntime(0.25f);
        Require(probe->elapsed == 0.5f && probe->startCount == 1, "Resume continues elapsed time");

        manager.RequestPausePlayMode();
        manager.ApplyPendingChanges();
        SoundEmitRequest queuedSound;
        queuedSound.seLabel = SE_LABEL::WALK;
        queuedSound.source = original;
        SoundEventSystem::GetInstance().Emit(queuedSound);
        // Stopと競合する再開・Scene変更があっても、Play開始前のSnapshotを優先する。
        manager.RequestStopPlayMode();
        manager.RequestResumePlayMode();
        manager.RequestChangeScene(DEBUG_SCENE);
        Require(manager.IsPaused(), "Stop must be deferred");
        manager.ApplyPendingChanges();
        scene = manager.GetCurrentScene();
        Require(manager.IsEditMode() && manager.GetCurrentSceneName() == TITLE, "Pause Stop restores original Scene type");
        Require(scene->SerializeScene() == snapshot, "Pause Stop restores complete Snapshot");
        Require(!scene->FindGameObjectByUUID(roofUuid)->GetActive(), "Stop must restore the hidden editing roof");
        Require(!sound.IsSEPlaying(SE_LABEL::WALK, original), "Stop discards SE voices");
        probe = scene->FindGameObjectByUUID(uuid)->GetComponent<LifecycleProbe>();
        Require(probe->startCount == 0 && probe->value == 7, "Restored Scene has no Runtime Start");

        manager.RequestEnterPlayMode();
        manager.ApplyPendingChanges();
        Require(probe->startCount == 1, "Next Play starts a fresh session");
        SoundEventSystem::GetInstance().Update(0.1f);
        Require(!sound.IsSEPlaying(SE_LABEL::WALK, original), "Stop discards pending sound events");
        manager.RequestStopPlayMode();
        manager.RequestPausePlayMode();
        manager.ApplyPendingChanges();
        Require(manager.IsEditMode() && manager.GetCurrentScene()->SerializeScene() == snapshot, "Play Stop restores Snapshot and wins over Pause");

        manager.RequestEnterPlayMode();
        manager.ApplyPendingChanges();
        manager.RequestPausePlayMode();
        manager.ApplyPendingChanges();
        manager.RequestChangeScene(DEBUG_SCENE);
        manager.ApplyPendingChanges();
        Require(manager.IsPaused() && manager.GetCurrentSceneName() == DEBUG_SCENE, "Scene change preserves Pause");
        manager.RequestStopPlayMode();
        manager.ApplyPendingChanges();
        Require(manager.GetCurrentSceneName() == TITLE && manager.GetCurrentScene()->SerializeScene() == snapshot, "Scene change retains original Snapshot");
        manager.Shutdown();
        std::filesystem::current_path(projectDirectory);
        std::cout << "PASS: deferred transitions, paused lifecycle/input, resume, both Stop paths, Snapshot, scene changes, sound cleanup\n";
        return 0;
    }
    catch (const std::exception& error)
    {
        manager.Shutdown();
        std::filesystem::current_path(projectDirectory);
        std::cerr << "FAIL: " << error.what() << '\n';
        return 1;
    }
}
