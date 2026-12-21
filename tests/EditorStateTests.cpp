#include "Animation/Animator.h"
#include "Animation/AnimationEventSound.h"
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
#include "TestSupport.h"
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <vector>
#include "RuntimeTestSupport.h"

class LifecycleProbe : public Component
{
    DECLARE_COMPONENT(LifecycleProbe)
public:
    explicit LifecycleProbe(GameObject* owner) : Component(owner) {}
    int mStartCount = 0;
    int mEditorStartCount = 0;
    int mUpdateCount = 0;
    int mUnscaledUpdateCount = 0;
    int mEditorUpdateCount = 0;
    float mElapsed = 0.0f;
    float mUnscaledElapsed = 0.0f;
    int mValue = 7;
    void StartRuntime() override { ++mStartCount; }
    void StartEditor() override { ++mEditorStartCount; }
    void UpdateRuntime() override
    {
        ++mUpdateCount;
        mElapsed += Time::GetDeltaTime();
        mUnscaledElapsed += Time::GetUnscaledDeltaTime();
    }
    void UpdateUnscaled() override { ++mUnscaledUpdateCount; }
    void UpdateEditor(float deltaTime) override { ++mEditorUpdateCount; }
    nlohmann::json SaveComponent() override { return { { "Value", mValue } }; }
    void LoadComponent(const nlohmann::json& data) override { mValue = data.at("Value"); }
};

namespace
{
    enum class UpdatePass
    {
        Runtime,
        LateRuntime,
        Editor,
        LateEditor
    };

    struct UpdateCall
    {
        std::string_view componentName;
        UpdatePass pass;
        float deltaTime;
        bool destroyRequested = false;

        bool operator==(const UpdateCall&) const = default;
    };

    /** @brief シーンから各更新が呼ばれた順と、そのときに受け取った秒数を記録する */
    class LateUpdateProbe : public Component
    {
        DECLARE_COMPONENT(LateUpdateProbe)
    public:
        LateUpdateProbe(GameObject* owner, std::vector<UpdateCall>& calls, std::string_view name, int updateOrder = 0)
            : Component(owner, updateOrder), mCalls(calls), mName(name)
        {
        }

        ~LateUpdateProbe() override
        {
            if (mDestroyed)
            {
                *mDestroyed = true;
            }
        }

        void UpdateRuntime() override
        {
            Record(UpdatePass::Runtime, Time::GetDeltaTime());
            if (mDestroyed)
            {
                mOwner->Destroy();
            }
        }

        void LateUpdateRuntime(float deltaTime) override
        {
            Require(deltaTime == Time::GetDeltaTime(), "LateUpdate must use the same clock as its argument");
            Record(UpdatePass::LateRuntime, deltaTime);
        }

        void UpdateEditor(float deltaTime) override { Record(UpdatePass::Editor, deltaTime); }
        void LateUpdateEditor(float deltaTime) override { Record(UpdatePass::LateEditor, deltaTime); }

        bool* mDestroyed = nullptr;  ///< 指定すると通常更新で破棄を予約し、解放されたときにtrueを記録する

    private:
        void Record(UpdatePass pass, float deltaTime)
        {
            mCalls.push_back({ mName, pass, deltaTime, mOwner->IsDestroyed() });
        }

        std::vector<UpdateCall>& mCalls;
        std::string_view mName;
    };

    /**
     * @brief 実際のSceneを使ってLateUpdateの順番と経過時間を確認する
     * @details
     * - EditとPauseで、すべての編集用更新の後にLateUpdateが来ることを調べる
     * - Playで、全体と個別の時間倍率、無効なComponentと非アクティブな親、破棄の順番を調べる
     */
    void TestLateUpdate()
    {
        std::vector<UpdateCall> calls;
        bool otherDestroyed = false;
        Scene scene;

        auto scaledObject = std::make_unique<GameObject>();
        scaledObject->SetTimeScale(2.0f);
        // 追加順を逆にして、LateUpdateもComponentの更新順で呼ばれるか確かめる。
        scaledObject->AddComponent<LateUpdateProbe>(calls, "second", 20);
        scaledObject->AddComponent<LateUpdateProbe>(calls, "first", 10);
        scaledObject->AddComponent<LateUpdateProbe>(calls, "disabled")->SetEnabled(false);
        scene.Instantiate(std::move(scaledObject));

        auto otherObject = std::make_unique<GameObject>();
        LateUpdateProbe* otherProbe = otherObject->AddComponent<LateUpdateProbe>(calls, "other");
        scene.Instantiate(std::move(otherObject));

        auto stoppedObject = std::make_unique<GameObject>();
        stoppedObject->SetTimeScale(0.0f);
        stoppedObject->AddComponent<LateUpdateProbe>(calls, "stopped");
        scene.Instantiate(std::move(stoppedObject));

        auto hiddenParent = std::make_unique<GameObject>();
        hiddenParent->SetActive(false);
        hiddenParent->AddComponent<LateUpdateProbe>(calls, "hidden parent");
        auto hiddenChild = std::make_unique<GameObject>();
        hiddenChild->GetTransform()->SetParent(hiddenParent->GetTransform(), false);
        hiddenChild->AddComponent<LateUpdateProbe>(calls, "hidden child");
        scene.Instantiate(std::move(hiddenParent));
        scene.Instantiate(std::move(hiddenChild));

        constexpr float FrameDeltaTime = 0.25f;
        const auto expectEditorFrame = [&](float lateDeltaTime)
        {
            const std::vector<UpdateCall> expected = {
                { "first", UpdatePass::Editor, FrameDeltaTime },
                { "second", UpdatePass::Editor, FrameDeltaTime },
                { "other", UpdatePass::Editor, FrameDeltaTime },
                { "stopped", UpdatePass::Editor, FrameDeltaTime },
                { "first", UpdatePass::LateEditor, lateDeltaTime },
                { "second", UpdatePass::LateEditor, lateDeltaTime },
                { "other", UpdatePass::LateEditor, lateDeltaTime },
                { "stopped", UpdatePass::LateEditor, lateDeltaTime }
            };
            Require(calls == expected, "Editor LateUpdate must run once after all editor updates with the mode's delta time");
            calls.clear();
        };

        scene.UpdateEditor(FrameDeltaTime);
        expectEditorFrame(FrameDeltaTime);
        scene.UpdateEditorPaused(FrameDeltaTime);
        expectEditorFrame(0.0f);

        otherProbe->mDestroyed = &otherDestroyed;
        const float previousTimeScale = Time::GetTimeScale();
        Time::SetTimeScale(0.5f);
        StepRuntime(scene, FrameDeltaTime);
        const float frameDeltaTimeAfterUpdate = Time::GetDeltaTime();
        Time::SetTimeScale(previousTimeScale);

        // 全体倍率0.5と個別倍率2が掛かる物、個別倍率1の物、停止中の物を同じフレームで比較する。
        const std::vector<UpdateCall> expected = {
            { "first", UpdatePass::Runtime, 0.25f },
            { "second", UpdatePass::Runtime, 0.25f },
            { "other", UpdatePass::Runtime, 0.125f },
            { "first", UpdatePass::LateRuntime, 0.25f },
            { "second", UpdatePass::LateRuntime, 0.25f },
            { "other", UpdatePass::LateRuntime, 0.125f, true },
            { "stopped", UpdatePass::LateRuntime, 0.0f }
        };
        Require(calls == expected, "Runtime LateUpdate must run once after all updates and before destroying objects");
        Require(otherDestroyed, "Scene must release the object after its LateUpdate");
        Require(frameDeltaTimeAfterUpdate == 0.125f, "An object's delta time must not leak past its LateUpdate");
    }
}

/**
 * @brief 実際のSceneManagerとComponentを使い、停止・再開・復元のライフサイクルを検証する
 * @return すべて成功した場合は0、失敗した場合は1
 */
int main()
{
    SceneManager& manager = SceneManager::GetInstance();
    const std::filesystem::path projectDirectory = std::filesystem::current_path();
    try
    {
        ComponentFactory::RegisterComponents();
        REGISTER_COMPONENT(LifecycleProbe)
        AssetRegistry::GetInstance().Init((projectDirectory / "assets").string());
        SoundDataBase::GetInstance().Init();
        SoundManager& sound = SoundManager::GetInstance();
        sound.SetMasterVolume(0.0f);

        // 既存SceneのJSONを変更せず、ファイルを持たない専用ディレクトリで空Sceneを生成する。
        const std::filesystem::path fixture = projectDirectory.parent_path() / "x64" / "EditorStateTests" / "fixture";
        std::filesystem::create_directories(fixture);
        std::filesystem::current_path(fixture);
        TestLateUpdate();
        manager.RequestChangeScene(SceneName::Title);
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
        LifecycleProbe* probe = original->AddComponent<LifecycleProbe>();
        Animator* playback = original->AddComponent<Animator>();
        const nlohmann::json editPlayback = playback->SaveComponent();
        AnimationEventSound* eventSound = original->AddComponent<AnimationEventSound>();
        scene->Instantiate(std::move(object));

        // 非表示の屋根自身は開始されないため、有効な親から参照してPlay時の表示を切り替える。
        GameObject* roof = GameObject::Instantiate("RuntimeRoof");
        roof->GetTransform()->SetParent(original->GetTransform(), false);
        roof->SetActive(false);
        const std::string roofUuid = roof->GetUUID();
        RoofVisibilityController* roofVisibility = original->AddComponent<RoofVisibilityController>();
        roofVisibility->LoadComponent({{"RoofObject", roofUuid}});
        scene->UpdateEditor(0.1f);
        const nlohmann::json snapshot = scene->SerializeScene();
        const std::string uuid = original->GetUUID();
        Require(probe->mEditorStartCount == 1 && probe->mStartCount == 0, "Edit lifecycle");
        Require(!roof->IsActive(), "Roof must stay hidden during editing");

        manager.RequestEnterPlayMode();
        Require(manager.IsEditMode() && probe->mStartCount == 0, "Play must be deferred");
        manager.ApplyPendingChanges();
        Require(manager.IsSimulationRunning() && manager.IsRuntimeSession() && !manager.IsPaused(), "Play state");
        Require(probe->mStartCount == 1, "Play starts components once");
        Require(roof->IsActive(), "Play must show the roof referenced by its active parent");
        StepRuntime(scene, 0.25f);
        Require(probe->mUpdateCount == 1 && probe->mElapsed == 0.25f, "Runtime advances");
        probe->mValue = 99;
        playback->Pause();
        playback->SetLoop(false);
        eventSound->SetEnabled(false);

        sound.PlayBGM(BGMLabel::TitleA);
        sound.PlaySE(SELabel::Walk, 1.0f, original);
        Require(sound.IsSEPlaying(SELabel::Walk, original), "Runtime SE created");
        InputAction::SetEnabled(true);
        DebugInput::SetEnabled(true);
        manager.RequestPausePlayMode();
        Require(manager.IsSimulationRunning(), "Pause must be deferred");
        manager.ApplyPendingChanges();
        Require(manager.IsPaused() && manager.IsRuntimeSession() && !manager.IsEditMode() && !manager.IsSimulationRunning(), "Pause state");
        Require(!InputAction::IsEnabled() && DebugInput::IsEnabled(), "Game input disabled; editor input retained");
        Require(!InputAction::Triggered(Action::Decide) && InputAction::GetAxis(Action::SelectVertical) == 0.0f, "Paused input is neutral");

        const int editorUpdates = probe->mEditorUpdateCount;
        // 複数フレームを経てもゲーム時間とStart回数が変わらず、編集用更新だけが動くことを確認する。
        for (int frame = 0; frame < 5; ++frame) scene->UpdateEditorPaused(0.1f);
        Require(probe->mUpdateCount == 1 && probe->mElapsed == 0.25f && probe->mStartCount == 1, "Pause freezes Runtime");
        Require(probe->mEditorUpdateCount == editorUpdates + 5, "Pause keeps editor updates");
        Require(roof->IsActive(), "Pause must preserve the runtime roof visibility");
        LifecycleProbe* added = original->AddComponent<LifecycleProbe>();
        Require(added->mStartCount == 1 && added->mEditorStartCount == 0, "Paused component uses Runtime lifecycle");
        auto spawned = std::make_unique<GameObject>();
        LifecycleProbe* spawnedProbe = spawned->AddComponent<LifecycleProbe>();
        spawned->SetTimeScale(2.0f);
        scene->Instantiate(std::move(spawned));
        scene->UpdateEditorPaused(0.1f);
        Require(spawnedProbe->mStartCount == 1 && spawnedProbe->mUpdateCount == 0, "Paused object initializes without updating");

        manager.RequestEnterPlayMode();
        manager.ApplyPendingChanges();
        Require(manager.IsPaused(), "EnterPlay cannot replace a paused session");
        manager.RequestResumePlayMode();
        Require(manager.IsPaused(), "Resume must be deferred");
        manager.ApplyPendingChanges();
        Require(manager.IsSimulationRunning() && manager.GetCurrentScene() == scene, "Resume retains Scene");
        Require(probe->mStartCount == 1 && added->mStartCount == 1, "Resume does not restart components");
        StepRuntime(scene, 0.25f);
        Require(probe->mElapsed == 0.5f && probe->mStartCount == 1, "Resume continues elapsed time");
        Require(spawnedProbe->mElapsed == 0.5f && spawnedProbe->mUnscaledElapsed == 0.25f, "Each update reads both clocks once per frame");

        Time::SetTimeScale(0.5f);
        Require(Time::GetDeltaTime() == 0.25f, "A new scale starts with the next frame");
        Time::SetGamePaused(true);
        Require(Time::GetDeltaTime() == 0.0f, "Opening pause stops the current frame");
        for (int frame = 0; frame < 2; ++frame)
        {
            Time::BeginFrame(0.25f);
            scene->UpdateUnscaled();
        }
        Require(Time::GetDeltaTime() == 0.0f && spawnedProbe->mUpdateCount == 1 && spawnedProbe->mElapsed == 0.5f &&
            spawnedProbe->mUnscaledUpdateCount == 2, "The unscaled pass updates on its own while gameplay time is stopped");

        InputAction::ChangeActionMap(ActionMap::UI);
        InputAction::RequestActionMapChange(ActionMap::Player);
        Time::RequestGameResume();
        Require(InputAction::GetCurrentActionMap() == ActionMap::UI && Time::GetDeltaTime() == 0.0f,
            "Closing input stays in the UI map with zero gameplay time");
        InputAction::ApplyPendingActionMap();
        StepRuntime(scene, 0.25f);
        Require(Time::GetDeltaTime() == 0.125f && InputAction::GetCurrentActionMap() == ActionMap::Player &&
            spawnedProbe->mUpdateCount == 2 && spawnedProbe->mElapsed == 0.75f && spawnedProbe->mUnscaledElapsed == 0.50f,
            "Gameplay resumes from the next frame with its original global and object scales");
        Time::SetTimeScale(1.0f);

        manager.RequestPausePlayMode();
        manager.ApplyPendingChanges();
        SoundEmitRequest queuedSound;
        queuedSound.seLabel = SELabel::Walk;
        queuedSound.source = original;
        SoundEventSystem::GetInstance().Emit(queuedSound);
        // Stopと競合する再開・Scene変更があっても、Play開始前のSnapshotを優先する。
        manager.RequestStopPlayMode();
        manager.RequestResumePlayMode();
        manager.RequestChangeScene(SceneName::DebugScene);
        Require(manager.IsPaused(), "Stop must be deferred");
        manager.ApplyPendingChanges();
        scene = manager.GetCurrentScene();
        Require(manager.IsEditMode() && manager.GetCurrentSceneName() == SceneName::Title, "Pause Stop restores original Scene type");
        Require(scene->SerializeScene() == snapshot, "Pause Stop restores complete Snapshot");
        Require(!scene->FindGameObjectByUUID(roofUuid)->IsActive(), "Stop must restore the hidden editing roof");
        Require(!sound.IsSEPlaying(SELabel::Walk, original), "Stop discards SE voices");
        probe = scene->FindGameObjectByUUID(uuid)->GetComponent<LifecycleProbe>();
        Require(scene->FindGameObjectByUUID(uuid)->GetComponent<Animator>()->SaveComponent() == editPlayback,
            "Stop restores animation playback settings");
        const AnimationEventSound* restoredSound = scene->FindGameObjectByUUID(uuid)->GetComponent<AnimationEventSound>();
        Require(restoredSound && restoredSound->IsEnabled(), "Stop restores animation event sound");
        Require(probe->mStartCount == 0 && probe->mValue == 7, "Restored Scene has no Runtime Start");

        manager.RequestEnterPlayMode();
        manager.ApplyPendingChanges();
        Require(probe->mStartCount == 1, "Next Play starts a fresh session");
        SoundEventSystem::GetInstance().Update(0.1f);
        Require(!sound.IsSEPlaying(SELabel::Walk, original), "Stop discards pending sound events");
        manager.RequestStopPlayMode();
        manager.RequestPausePlayMode();
        manager.ApplyPendingChanges();
        Require(manager.IsEditMode() && manager.GetCurrentScene()->SerializeScene() == snapshot, "Play Stop restores Snapshot and wins over Pause");

        manager.RequestEnterPlayMode();
        manager.ApplyPendingChanges();
        manager.RequestPausePlayMode();
        manager.ApplyPendingChanges();
        manager.RequestChangeScene(SceneName::DebugScene);
        manager.ApplyPendingChanges();
        Require(manager.IsPaused() && manager.GetCurrentSceneName() == SceneName::DebugScene, "Scene change preserves Pause");
        manager.RequestStopPlayMode();
        manager.ApplyPendingChanges();
        Require(manager.GetCurrentSceneName() == SceneName::Title && manager.GetCurrentScene()->SerializeScene() == snapshot, "Scene change retains original Snapshot");
        manager.Uninit();
        std::filesystem::current_path(projectDirectory);
        std::cout << "PASS: LateUpdate order and time, deferred transitions, paused lifecycle/input, resume, both Stop paths, Snapshot, scene changes, sound cleanup\n";
        return 0;
    }
    catch (const std::exception& error)
    {
        manager.Uninit();
        std::filesystem::current_path(projectDirectory);
        std::cerr << "FAIL: " << error.what() << '\n';
        return 1;
    }
}
