#include "Debugger.h"
#include "GameObject.h"
#include "Component.h"
#include "SceneManager.h"
#include <string>
#include "ComponentFactory.h"
#include "DebugInput.h"
#include <iostream>
#include "ImGuizmo.h"
#include "CameraComponent.h"
#include <imgui_internal.h>
#include <algorithm>
#include <numeric>
#include "SoundDataBase.h"
#include "Render/Light/LightManager.h"
#include "Renderer.h"
#include "System/Render/Shadow/ShadowRenderer.h"
#include "UI/RectTransform.h"
#include "Prefab/PrefabUtility.h"
#include "Prefab/PrefabInstance.h"

#pragma execution_character_set("utf-8")
Debugger::Debugger() : isInitialized(false)
{

}

Debugger::~Debugger()
{
    Shutdown();
}



void Debugger::Initialize(HWND hWnd, ComPtr<ID3D11Device> device, ComPtr<ID3D11DeviceContext> context)
{
    if (isInitialized)
    {
        return;
    }

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;   // キーボードの入力を有効化
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;       //ドッキングを有効か
    io.ConfigFlags |= ImGuiConfigFlags_ViewportsEnable;     // ImGuiウィンドウをゲームウィンドウの外へ分離可能にする
    io.ConfigDpiScaleFonts = true;      //モニターのDPIに合わせて、ImGuiの文字サイズを自動調整します。
    io.ConfigDpiScaleViewports = true;  //モニターのDPIに合わせて、分離されたImGuiウィンドウの大きさや位置を調整する

    // プレハブの確認文と失敗理由を日本語で読めるよう、Windowsの日本語フォントを使う。
    char windowsDirectory[MAX_PATH]{};
    GetWindowsDirectoryA(windowsDirectory, MAX_PATH);
    const std::string fontPath = std::string(windowsDirectory) + "/Fonts/meiryo.ttc";
    if (GetFileAttributesA(fontPath.c_str()) != INVALID_FILE_ATTRIBUTES)
    {
        io.Fonts->AddFontFromFileTTF(fontPath.c_str(), 16.0f);
    }

    ImGui::StyleColorsDark();

    // ImGuiのWindows用バックエンドとDirectX11用バックエンドの初期化をする
    ImGui_ImplWin32_Init(hWnd);
    ImGui_ImplDX11_Init(device.Get(), context.Get());

    activeWindow = hWnd;
    isInitialized = true;
}

void Debugger::Shutdown()
{
    if (!isInitialized)
    {
        return;
    }

    //DirectXのDeviceとContextが有効なうちにImGui側のGPUリソースを解放する。
    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();

    activeWindow = nullptr;
    selectedObject = nullptr;
    isInitialized = false;
}

/**
 * @brief 、ImGuiが入力を受け取る対象のWin32ウィンドウを、別のHWNDへ切り替える
 *
 * @param hWnd
 */
void Debugger::SetActiveWindow(HWND hWnd)
{
    //初期化できてなく、現在すでに登録されているウィンドウと、新しく渡されたウィンドウが同じ場合しょりしない
    if (!isInitialized || !hWnd || activeWindow == hWnd)
    {
        return;
    }
    ImGui_ImplWin32_Shutdown(); //ImGuiのWin32バックエンドを終了
    ImGui_ImplWin32_Init(hWnd); //新しいウィンドウで再初期化
    activeWindow = hWnd;
}


void Debugger::BeginFrame(Renderer* renderer)
{
    if (!isInitialized)
    {
        return;
    }

    if (!isDebug)return;


    ImGui_ImplDX11_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();

    ImGuiDockNodeFlags dockspace_flags = ImGuiDockNodeFlags_PassthruCentralNode;


    // 第1引数 (ImGuiID): 0 （メインビューポートを対象にする場合は 0 でOK）
    // 第2引数 (const ImGuiViewport*): ImGui::GetMainViewport() （メインの画面）
    // 第3引数 (ImGuiDockNodeFlags): 設定したフラグ
    ImGui::DockSpaceOverViewport(0, ImGui::GetMainViewport(), dockspace_flags);

    ImGuizmo::BeginFrame();





    //Ctrl + sでシーン情報保存
    if (SceneManager::GetInstance().IsEditMode() && DebugInput::GetKeyPress(VK_CONTROL) && DebugInput::GetKeyTrigger(VK_S))
    {
        SceneManager::GetInstance().GetCurrentScene()->SaveSceneObj();
    }

    ShowCurrentSceneName();
    ShowPerformanceWindow();    //パフォーマンスを計測
    SoundDataBase::GetInstance().DebugWindow();     //サウンドの設定ウィンドウ
    LightManager::GetInstance().DebugWindow();
	if (ShadowRenderer* shadowRenderer = Renderer::GetShadowRenderer())
	{
		shadowRenderer->DebugWindow();
	}

    renderer->DrawPostProcessDebugWindow();     //ポストプロセスのデバッグウィンドウ


    DebugDrawRay();

    ShowSceneObjList(SceneManager::GetInstance().GetCurrentScene()->GetRawCurrentSceneGameObjects());
}

/**
 * @brief フレームの開始時の時間を伝える
 *
 */
void Debugger::RecordFrameStart()
{
    const auto now = std::chrono::steady_clock::now();

    //前回のフレーム開始時刻と今回のフレーム開始時刻の差を計算
    if (hasFrameTimestamp)
    {
        latestFrameTimeMs =  std::chrono::duration<float, std::milli>(now - lastFrameTimestamp).count();
    }
    lastFrameTimestamp = now;
    hasFrameTimestamp = true;   //最初の呼び出しでは前回時刻がないため、hasFrameTimestampがfalseになっており、時間の計算は行わない
}

/**
 * @brief Update処理にかかった時間を記録する
 *
 * @param[in] milliseconds Update処理時間（ミリ秒）
 */
void Debugger::RecordUpdateTime(float milliseconds)
{
    latestUpdateTimeMs = milliseconds;
}

/**
 * @brief Draw処理にかかって時間を記録する
 *
 * UpdateとDrawをまとめて履歴確定させる
 * @param milliseconds Draw処理時間（ミリ秒）
 */
void Debugger::RecordDrawTime(float milliseconds)
{
    latestDrawTimeMs = milliseconds;

    frameTimeHistory[performanceHistoryOffset] = latestFrameTimeMs;
    updateTimeHistory[performanceHistoryOffset] = latestUpdateTimeMs;
    drawTimeHistory[performanceHistoryOffset] = latestDrawTimeMs;

    performanceHistoryOffset =
        (performanceHistoryOffset + 1) % PerformanceHistorySize;
    performanceHistoryCount =
        (std::min)(performanceHistoryCount + 1, PerformanceHistorySize);
}

/**
 * @brief パフォーマンス計測するGUIを描画
 *FPSフレーム時間、Updateの処理にかかった時間、Drawの処理にかかった時間、GameObject数、Component数、過去の処理時間グラフを描画
 */
void Debugger::ShowPerformanceWindow()
{

    ImGui::SetNextWindowSize(ImVec2(430, 430), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("Performance"))
    {
        ImGui::End();
        return;
    }

    const float fps = latestFrameTimeMs > 0.0f ? 1000.0f / latestFrameTimeMs : 0.0f;    //1フレームに書かかれた時間をミリ秒で表した値です

    //履歴データから平均値を求める
    const auto average = [this](const auto& history)
    {
        if (performanceHistoryCount == 0)
        {
            return 0.0f;
        }

        //指定範囲を合計する
        const float total = std::accumulate
        (
            history.begin(),
            history.begin() + performanceHistoryCount,
            0.0f
        );
        return total / static_cast<float>(performanceHistoryCount); //平均を求める
    };


    ImGui::Text("FPS: %.1f", fps);
    ImGui::Text("Frame:  %.3f ms (avg %.3f)", latestFrameTimeMs, average(frameTimeHistory));
    ImGui::Text("Update: %.3f ms (avg %.3f)", latestUpdateTimeMs, average(updateTimeHistory));
    ImGui::Text("Draw:   %.3f ms (avg %.3f)", latestDrawTimeMs, average(drawTimeHistory));


    const float updateAndDrawTimeMs = latestUpdateTimeMs + latestDrawTimeMs;
    const float cpuUsageInFrame = latestFrameTimeMs > 0.0f ? updateAndDrawTimeMs / latestFrameTimeMs * 100.0f : 0.0f; //1フレームの時間でUpdateとDrawが何％を占めたか

    ImGui::Text("CPU work in frame: %.1f%%", cpuUsageInFrame);

    const auto objects = SceneManager::GetInstance().GetCurrentScene()->GetRawCurrentSceneGameObjects();
    size_t componentCount = 0;
    for (const auto* object : objects)
    {
        componentCount += object->components.size();
    }

    ImGui::Separator();
    ImGui::Text("GameObjects: %zu", objects.size());    //ゲームオブジェクト数表示
    ImGui::Text("Components:  %zu", componentCount);    //コンポーネント数表示

    ImGui::SeparatorText("History (latest 180 frames)");
    const float graphMax = (std::max)({
        16.67f,
        *std::max_element(frameTimeHistory.begin(), frameTimeHistory.end()),
        *std::max_element(updateTimeHistory.begin(), updateTimeHistory.end()),
        *std::max_element(drawTimeHistory.begin(), drawTimeHistory.end())
    });
    const int graphOffset = performanceHistoryCount == PerformanceHistorySize
        ? static_cast<int>(performanceHistoryOffset)
        : 0;

    ImGui::PlotLines(
        "Frame ms",
        frameTimeHistory.data(),
        static_cast<int>(performanceHistoryCount),
        graphOffset,
        nullptr,
        0.0f,
        graphMax,
        ImVec2(0.0f, 70.0f));
    ImGui::PlotLines(
        "Update ms",
        updateTimeHistory.data(),
        static_cast<int>(performanceHistoryCount),
        graphOffset,
        nullptr,
        0.0f,
        graphMax,
        ImVec2(0.0f, 70.0f));
    ImGui::PlotLines(
        "Draw ms",
        drawTimeHistory.data(),
        static_cast<int>(performanceHistoryCount),
        graphOffset,
        nullptr,
        0.0f,
        graphMax,
        ImVec2(0.0f, 70.0f));

    ImGui::End();
}

void Debugger::EndFrame()
{
    if (!isInitialized)
    {
        return;
    }
    if (!isDebug)return;

    ImGui::Render();
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());

    // 画面外に飛び出したImGuiウィンドウを描画する
    ImGuiIO& io = ImGui::GetIO();
    if (io.ConfigFlags & ImGuiConfigFlags_ViewportsEnable)
    {
        // コンテキストのバックアップ（DirectXの現在の状態を保持するため）
        ID3D11DeviceContext* backup_context = nullptr;

        ImGui::UpdatePlatformWindows();
        ImGui::RenderPlatformWindowsDefault();
    }
}


void Debugger::ShowSceneObjList(const std::vector<GameObject*>m_Objects)
{

    if (!isInitialized)
    {
        return;
    }

    ShowHierarchy(m_Objects);
    ShowInspector();

   

    
}

/**
 * @brief ヒエラルキーと、Edit中だけ使用できるプレハブ生成操作を表示する
 * @param objects 表示するシーンのオブジェクト一覧
 */
void Debugger::ShowHierarchy(const std::vector<GameObject*>& objects)
{
    // ImGui ウィンドウ
    ImGui::SetNextWindowSize(ImVec2(300, 200), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowPos(ImVec2(10, 10), ImGuiCond_FirstUseEver);
    ImGui::Begin("Hierarchy");


    for (auto& obj : objects)
    {
		// 親があるオブジェクトは子として再起描画するため、親がないオブジェクトのみを描画する
        if (obj->GetParent() == nullptr)
        {
            DrawObjectTree(obj);
        }
    }

    ImGui::Separator();

    //ゲームオブジェクトをGUIで動的生成
    GenerateGameObject();

    //ゲームオブジェクトセーブ
    if (SceneManager::GetInstance().IsEditMode() && ImGui::Button("Save GameObject"))
    {
        SceneManager::GetInstance().GetCurrentScene()->SaveSceneObj();
    }

    ImGui::BeginDisabled(!SceneManager::GetInstance().IsEditMode());
    if (ImGui::CollapsingHeader("Prefabs"))
    {
        if (!hasLoadedPrefabNames)
        {
            // 起動直後でも一覧が空にならないよう、初めて開いた時だけ既存ファイルを走査する。
            prefabNames = PrefabUtility::GetPrefabNames();
            hasLoadedPrefabNames = true;
        }
        // ファイル走査によるフレーム負荷を避け、明示的な更新と保存成功時だけ一覧を取り直す。
        if (ImGui::Button("Refresh"))
        {
            prefabNames = PrefabUtility::GetPrefabNames();
            hasLoadedPrefabNames = true;
        }
        for (const std::string& name : prefabNames)
        {
            bool openDeletePopup = false;
            ImGui::PushID(name.c_str());
            ImGui::Text("%s", name.c_str());
            ImGui::SameLine();
            if (ImGui::Button("Instantiate"))
            {
                GameObject* root = PrefabUtility::InstantiatePrefab(name);
                if (root)
                {
                    selectedObject = root;
                }
                prefabMessage = root ? "生成しました" : "生成に失敗しました（ファイル・コンソールを確認）";
            }
            ImGui::SameLine();
            if (ImGui::Button("Delete"))
            {
                prefabDeleteName = name;
                prefabDeleteInstanceCount = PrefabUtility::FindInstances(name).size();
                openDeletePopup = true;
            }
            ImGui::PopID();
            if (openDeletePopup)
            {
                // 確認画面は一覧項目のIDスコープ外にあるため、項目IDを外してから開く。
                ImGui::OpenPopup("Confirm Delete Prefab");
            }
        }
        ImGui::Text("%s", prefabMessage.c_str());
    }
    ImGui::EndDisabled();

    if (ImGui::BeginPopupModal("Confirm Delete Prefab", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
    {
        const std::string message = "プレハブ " + prefabDeleteName + " を削除します。シーン内の " +
            std::to_string(prefabDeleteInstanceCount) + " 個のインスタンスは紐付けが外れます（オブジェクト自体は残ります）。";
        ImGui::TextWrapped("%s", message.c_str());
        ImGui::BeginDisabled(!SceneManager::GetInstance().IsEditMode());
        if (ImGui::Button("Confirm") && SceneManager::GetInstance().IsEditMode())
        {
            const std::string deletingName = prefabDeleteName;
            if (PrefabUtility::DeletePrefab(deletingName))
            {
                prefabNames = PrefabUtility::GetPrefabNames();
                hasLoadedPrefabNames = true;
                if (prefabInspectorPrefabName == deletingName)
                {
                    prefabInspectorPrefabFileExists = false;
                }
                prefabMessage = "削除しました: " + deletingName;
            }
            else
            {
                prefabMessage = "削除に失敗しました: " + deletingName;
            }
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndDisabled();
        ImGui::SameLine();
        if (ImGui::Button("Cancel"))
        {
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }

    ImGui::End();
}


void Debugger::DrawObjectTree(GameObject* obj)
{
    const auto& children = obj->GetChildren();

    ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_OpenOnArrow;

    // 選択中のオブジェクトを強調表示
    if (selectedObject == obj)
        flags |= ImGuiTreeNodeFlags_Selected;

    // 子がいないのは末端ノード（矢印を表示しない）
    if (children.empty())
        flags |= ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen;

    ImGui::PushID((void*)obj);// 同名オブジェクトが複数いてもIDを区別する

    bool isOpen = ImGui::TreeNodeEx(obj->GetName().c_str(), flags);

    // クリックで選択
    if (ImGui::IsItemClicked())
    {
        selectedObject = obj;
    }

    if (isOpen && !children.empty())
    {
        for (auto& child : children)
        {
            DrawObjectTree(child);
        }
        ImGui::TreePop();
    }

    ImGui::PopID();
}


/** @brief 選択中のオブジェクトの設定と、所属するプレハブの保存・更新操作を表示する */
void Debugger::ShowInspector()
{
    ImGui::SetNextWindowSize(ImVec2(300, 400), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowPos(ImVec2(270, 10), ImGuiCond_FirstUseEver);
    ImGui::Begin("Inspector");

    if (selectedObject != nullptr && selectedObject->GetIsDestroy())
    {
        selectedObject = nullptr;
    }

    if (selectedObject == nullptr)
    {
        prefabSelectionUuid.clear();
        ImGui::Text("No object selected");
        ImGui::End();
        return;
    }

    // オブジェクト名表示
    ImGui::Text("Name: %s", selectedObject->GetName().c_str());
    ImGui::Separator();

    // ゲームオブジェクトのデバッグ
    selectedObject->DebugGameObject();

    // Inspector描画中にvectorから削除するとイテレータが無効になるため、
    // 削除対象を記録して一覧の描画後に削除する。
    Component* componentToRemove = nullptr;

    // コンポーネントのデバッグ
    for (auto& component : selectedObject->components)
    {
        ImGui::Dummy(ImVec2(0, 2));
        ImGui::Separator();
        ImGui::Dummy(ImVec2(0, 2));

        ImGui::PushID(component.get());

        const bool isSpatialComponent =
            dynamic_cast<Transform*>(component.get()) != nullptr ||
            dynamic_cast<RectTransform*>(component.get()) != nullptr;
        bool keepComponent = true;  //そのコンポーネントを残すかどうか、最初は削除されないのでtrue

        bool isOpen;

        // コンポーネントの開閉状態に関係なく、有効・無効をヘッダーのチェックマークで切り替えられるようにする。
        bool isComponentEnabled = component->GetEnable();
        if (ImGui::Checkbox("##ComponentEnabled", &isComponentEnabled))
        {
            component->SetEnable(isComponentEnabled);
        }
        ImGui::SameLine();

        if (isSpatialComponent)
        {
            isOpen = ImGui::CollapsingHeader(component->GetTypeName());
        }
        //Transform系以外なら閉じるための「×」を表示
        else
        {
            isOpen = ImGui::CollapsingHeader(component->GetTypeName(),&keepComponent);
        }

        //削除対象を記録する　削除は後程行う
        if (!keepComponent)
        {
            componentToRemove = component.get();
        }

        if (isOpen)
        {
            component->DebugComponent();
        }

        ImGui::PopID();
    }

    if (componentToRemove)
    {
        selectedObject->RemoveComponent(componentToRemove);
    }

  
    // コンポーネント追加
    ImGui::Separator();
    AddComponentOnGUI(selectedObject);


    auto transform = selectedObject->GetComponent<Transform>();
    if (transform)
    {
        Scene* scene = SceneManager::GetInstance().GetCurrentScene();
        if (scene && !scene->GetSceneCameraComponents().empty())
        {
            Matrix view = scene->GetSceneCameraComponents()[0]->GetViewMatrix();
            Matrix proj = scene->GetSceneCameraComponents()[0]->GetProjectionMatrix();
            DrawTransformGizmo(*transform, view, proj);
        }
    }

    ShowPrefabInspector();
    ImGui::End();
}

/** @brief 保存失敗の理由を表示し、成功時だけプレハブ一覧を更新する */
void Debugger::SaveSelectedPrefab()
{
    const std::string name = prefabNameBuffer;
    if (!PrefabUtility::IsValidPrefabName(name))
    {
        prefabMessage = "名前が不正です（半角英数字・_・- のみ）";
    }
    else if (!PrefabUtility::CanSaveAsPrefab(selectedObject))
    {
        prefabMessage = "入れ子プレハブは保存できません";
    }
    else if (!PrefabUtility::SavePrefab(selectedObject, name))
    {
        prefabMessage = "書き込みに失敗しました";
    }
    else
    {
        prefabMessage = "保存しました: " + name;
        prefabNames = PrefabUtility::GetPrefabNames();
        hasLoadedPrefabNames = true;
        prefabInspectorPrefabName = name;
        prefabInspectorPrefabFileExists = true;
    }
}

/** @brief 子からルートへの案内と、確認を伴うプレハブ保存・更新をEdit中に提供する */
void Debugger::ShowPrefabInspector()
{
    const std::string uuid = selectedObject->GetUUID();
    PrefabInstance* instance = selectedObject->GetComponent<PrefabInstance>();
    const std::string name = instance ? instance->GetPrefabName() : selectedObject->GetName();
    if (prefabSelectionUuid != uuid)
    {
        prefabSelectionUuid = uuid;
        strncpy_s(prefabNameBuffer, name.c_str(), _TRUNCATE);
        prefabInspectorPrefabName = instance ? name : "";
        // ファイル走査を毎フレーム繰り返さないよう、選択が変わった時だけ存在状態を更新する。
        prefabInspectorPrefabFileExists = instance && PrefabUtility::PrefabFileExists(name);
    }
    ImGui::Separator();
    ImGui::PushID(uuid.c_str());
    const bool isEdit = SceneManager::GetInstance().IsEditMode();
    ImGui::BeginDisabled(!isEdit);
    GameObject* root = PrefabUtility::FindInstanceRoot(selectedObject);
    if (root && root != selectedObject)
    {
        ImGui::Text("プレハブ %s のインスタンスの一部です",
            root->GetComponent<PrefabInstance>()->GetPrefabName().c_str());
        if (ImGui::Button("Select Prefab Root"))
        {
            selectedObject = root;
        }
    }
    else
    {
        ImGui::InputText("Prefab Name", prefabNameBuffer, sizeof(prefabNameBuffer));
        ImGui::Text("半角英数字・_・- のみ");
        if (ImGui::Button("Save as Prefab"))
        {
            // 外部で追加されたファイルも上書き確認できるよう、保存操作時だけ存在を再確認する。
            const auto currentNames = PrefabUtility::GetPrefabNames();
            if (std::find(currentNames.begin(), currentNames.end(), prefabNameBuffer) != currentNames.end())
            {
                prefabAction = 1;
                ImGui::OpenPopup("Confirm Prefab");
            }
            else
            {
                SaveSelectedPrefab();
            }
        }
        if (instance)
        {
            if (prefabInspectorPrefabName == name && prefabInspectorPrefabFileExists)
            {
                ImGui::Text("Prefab: %s", name.c_str());
                if (ImGui::Button("Revert This Instance"))
                {
                    prefabAction = 2;
                    ImGui::OpenPopup("Confirm Prefab");
                }
                const size_t count = PrefabUtility::FindInstances(name).size();
                const std::string label = "Update All Instances In Scene (" + std::to_string(count) + ")";
                if (ImGui::Button(label.c_str()))
                {
                    prefabAction = 3;
                    ImGui::OpenPopup("Confirm Prefab");
                }
            }
            else
            {
                ImGui::Text("Prefab: %s（ファイルがありません）", name.c_str());
                if (ImGui::Button("Unlink"))
                {
                    PrefabUtility::UnlinkFromPrefab(selectedObject);
                    prefabInspectorPrefabName.clear();
                    prefabInspectorPrefabFileExists = false;
                    prefabMessage = "プレハブとの紐付けを解除しました";
                }
            }
        }
    }
    ImGui::EndDisabled();
    if (ImGui::BeginPopupModal("Confirm Prefab", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
    {
        const char* messages[] = { "",
            "上書きすると、このオブジェクトの内容がプレハブ全体に反映されます。",
            "このインスタンスで変えた値はプレハブの値に戻ります。",
            "各インスタンスで個別に変えた値はプレハブの値に戻ります。" };
        ImGui::Text("%s", messages[prefabAction]);
        ImGui::BeginDisabled(!isEdit);
        if (ImGui::Button("Confirm") && isEdit)
        {
            if (prefabAction == 1)
            {
                SaveSelectedPrefab();
            }
            else if (prefabAction == 2)
            {
                GameObject* replacement = PrefabUtility::UpdateInstance(selectedObject);
                if (replacement)
                {
                    // 更新で旧オブジェクトは破棄されるため、新しく生成されたルートを選び直す。
                    selectedObject = replacement;
                }
                prefabMessage = replacement ? "プレハブの値に戻しました" : "更新に失敗しました（詳細はコンソール）";
            }
            else if (prefabAction == 3)
            {
                const size_t count = PrefabUtility::FindInstances(name).size();
                const auto updated = PrefabUtility::UpdateAllInstances(name);
                // 一括更新でも以前のポインターは使えないため、維持されるUUIDで選択対象を復元する。
                for (GameObject* replacement : updated)
                {
                    if (replacement->GetUUID() == uuid)
                    {
                        selectedObject = replacement;
                    }
                }
                prefabMessage = std::to_string(count) + " 個中 " + std::to_string(updated.size()) + " 個を更新しました";
                if (updated.size() != count)
                {
                    prefabMessage += "（詳細はコンソール）";
                }
            }
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndDisabled();
        ImGui::SameLine();
        if (ImGui::Button("Cancel"))
        {
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
    ImGui::Text("%s", prefabMessage.c_str());
    ImGui::PopID();
}


/** @brief 現在の状態と許可された遷移を表示し、操作結果をフレーム末尾へ予約する */
void Debugger::ShowCurrentSceneName()
{
    if (!isInitialized)
    {
        return;
    }

    // ImGui ウィンドウ
    ImGui::SetNextWindowSize(ImVec2(300, 200), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowPos(ImVec2(20, 10), ImGuiCond_FirstUseEver);
    ImGui::Begin("SceneList");

    SceneManager& sceneManager = SceneManager::GetInstance();
    ImGui::Text("Current Scene: %s",SceneNameToString(sceneManager.GetCurrentSceneName()));
	// 遷移可能な操作だけを示し、PauseをEditと取り違えて新しいセッションを開始しない。
	switch (sceneManager.GetEditorState())
	{
	case EditorState::Edit:
		ImGui::TextUnformatted("Mode: Edit");
		if (ImGui::Button("Play")) sceneManager.RequestEnterPlayMode();
		break;
	case EditorState::Play:
		ImGui::TextUnformatted("Mode: Play");
		if (ImGui::Button("Pause")) sceneManager.RequestPausePlayMode();
		ImGui::SameLine();
		if (ImGui::Button("Stop")) sceneManager.RequestStopPlayMode();
		break;
	case EditorState::Pause:
		ImGui::TextUnformatted("Mode: Pause");
		if (ImGui::Button("Resume")) sceneManager.RequestResumePlayMode();
		ImGui::SameLine();
		if (ImGui::Button("Stop")) sceneManager.RequestStopPlayMode();
		break;
	}
    ImGui::Separator();

    if (ImGui::Button("TestScene"))
    {
       sceneManager.RequestChangeScene(TEST);
    }
    else if (ImGui::Button("TestScene2"))
    {
        sceneManager.RequestChangeScene(TEST2);

    }
    else if (ImGui::Button("Title"))
    {
        sceneManager.RequestChangeScene(TITLE);

    }
 
    ImGui::End();
}

//GUI上からゲームオブジェクトを生成する
void Debugger::GenerateGameObject()
{

    static char genObjName[64] = "";
    static GameObjectSpace selectedSpace = GameObjectSpace::World;

    if (ImGui::BeginCombo(
        "Object Type",
        GameObjectSpaceToString(selectedSpace)))
    {
        for (int index = 0;
            index < static_cast<int>(GameObjectSpace::MAX);
            ++index)
        {
            const GameObjectSpace space =
                static_cast<GameObjectSpace>(index);
            const bool isSelected = selectedSpace == space;

            if (ImGui::Selectable(
                GameObjectSpaceToString(space),
                isSelected))
            {
                selectedSpace = space;
            }

            if (isSelected)
            {
                ImGui::SetItemDefaultFocus();
            }
        }

        ImGui::EndCombo();
    }

    ImGui::InputText("createName", genObjName, sizeof(genObjName));
    if (ImGui::Button("Generate"))
    {
        GameObject::Instantiate(genObjName, selectedSpace);

        genObjName[0] = '\0';
    }
}

/**
 * @brief JSON復元と同じ登録一覧を使い、GUIから追加できる型の不一致を防ぐ
 * @param gameObject 選択したComponentの追加先
 */
void Debugger::AddComponentOnGUI(GameObject* gameObject)
{
    ImGui::Dummy(ImVec2(0, 4));
    ImGui::Separator();
    ImGui::Dummy(ImVec2(0, 4));
    const auto names = ComponentFactory::GetRegisteredTypeNames();
    if (names.empty()) return;
    //先頭コンポーネントの名前を取得
    static std::string currentSelected = names.front();

    if (ImGui::BeginCombo("Select AddCompoent", currentSelected.c_str()))
    {
        //選択できるコンポーネントを表示
        for (const auto& name : names)
        {
            bool is_selected = (currentSelected == name);
            //ユーザーの選択判定
            if (ImGui::Selectable(name.c_str(), is_selected))
            {
                currentSelected = name;
            }
        }
        ImGui::EndCombo();
    }

    if (ImGui::Button("Add"))
    {
        //オブジェクトに対象コンポーネントを追加
        ComponentFactory::CreateComponent(currentSelected, gameObject);
    }
}

void Debugger::DebugDrawRay()
{
    if (!isInitialized)
    {
        return;
    }

   /* for (auto& line : Physics2D::s_DebugLines)
    {
        LineRenderer::DrawLine(line.start, line.end, line.color);
    }
    Physics2D::s_DebugLines.clear();*/

}


void Debugger::DrawTransformGizmo(Transform& transform, const DirectX::XMMATRIX& viewMatrix, const DirectX::XMMATRIX& projMatrix)
{
    // 1. 今のTransformから行列を作成
    Matrix localMatrix = Matrix::CreateScale(transform.GetLocalScale()) *
        Matrix::CreateFromQuaternion(transform.GetLocalRotation()) *
        Matrix::CreateTranslation(transform.GetLocalPosition());

    // DirectX(SimpleMath)とImGuizmo(OpenGL形式)の並び順のズレを「転置」で直す
    Matrix gizmoWorld = localMatrix;
    Matrix gizmoView = Matrix(viewMatrix);
    Matrix gizmoProj = Matrix(projMatrix);

    float floatWorld[16];
    float floatView[16];
    float floatProj[16];
    memcpy(floatWorld, &gizmoWorld, sizeof(float) * 16);
    memcpy(floatView, &gizmoView, sizeof(float) * 16);
    memcpy(floatProj, &gizmoProj, sizeof(float) * 16);

    // 2. ★修正：ギズモを描画するウィンドウの描画リストを明示的に指定する
    // これにより、飛び出したインスペクターウィンドウの上にも正しく追従します
    ImGuizmo::SetDrawlist(ImGui::GetForegroundDrawList(ImGui::GetMainViewport()));

    // ウィンドウの絶対座標とサイズを取得してギズモの描画範囲を決める
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGuizmo::SetRect(viewport->Pos.x, viewport->Pos.y, viewport->Size.x, viewport->Size.y);
    ImGuizmo::SetOrthographic(false);

    // 3. ギズモの操作モードの設定
    static ImGuizmo::OPERATION currentOp = ImGuizmo::TRANSLATE;
    static ImGuizmo::MODE currentMode = ImGuizmo::LOCAL;

    // ギズモの描画と操作受付
    if (DebugInput::GetKeyTrigger(VK_W)|| ImGui::Button("Translate (W)"))currentOp = ImGuizmo::TRANSLATE;
    ImGui::SameLine();

    if (DebugInput::GetKeyTrigger(VK_E)|| ImGui::Button("Rotate (E)"))currentOp = ImGuizmo::ROTATE;
    ImGui::SameLine();

    if (DebugInput::GetKeyTrigger(VK_R) || ImGui::Button("Rotate (R)"))currentOp = ImGuizmo::SCALE;

    ImGuizmo::Manipulate(floatView, floatProj, currentOp, currentMode, floatWorld);

    // 4. マウス操作をTransformに書き戻す
    if (ImGuizmo::IsUsing())
    {
        float newPos[3], newRot[3], newScale[3];

        // 変化した行列(floatWorld)から、Pos, Rot(オイラー度数), Scaleを分解抽出
        ImGuizmo::DecomposeMatrixToComponents(floatWorld, newPos, newRot, newScale);

        //Transform クラスの定義（float 3つを受け取る）に合わせて反映
        transform.SetLocalPosition(newPos[0], newPos[1], newPos[2]);
        transform.SetLocalScale(newScale[0], newScale[1], newScale[2]);

        // 回転の反映（度数をラジアンに変換してクォータニオンを再構築）
        transform.SetLocalRotation(newRot[0], newRot[1], newRot[2]);
    }
}
