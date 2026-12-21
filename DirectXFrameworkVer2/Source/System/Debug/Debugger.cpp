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
#include "System/Debug/PrefabEditorPanel.h"
#include "System/Debug/DebugDrawSettings.h"
#include "BoxCollider.h"
#include "MeshRenderer.h"
#include "SceneCameraController.h"
#include "StaticMesh.h"
#include "EditorPicking.h"
#include "System/GameLoop/FrameRateSettings.h"
#include <optional>

Debugger::Debugger() : mIsInitialized(false)
{

}

Debugger::~Debugger()
{
    Uninit();
}



void Debugger::Init(HWND hWnd, ID3D11Device* device, ID3D11DeviceContext* context)
{
    if (mIsInitialized || !hWnd || !device || !context)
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
    ImGui_ImplDX11_Init(device, context);

    mHostWindow = hWnd;
    mIsInitialized = true;
}

void Debugger::Uninit()
{
    if (!mIsInitialized)
    {
        return;
    }

    //DirectXのDeviceとContextが有効なうちにImGui側のGPUリソースを解放する。
    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();

    mHostWindow = nullptr;
    mSelectedObject = nullptr;
    mIsInitialized = false;
    mIsFrameStarted = false;
}

/**
 * @details
 * - 表示状態が変わらない場合は何もしない
 * - 表示状態を記録する。初期化前なら、ImGuiに触れずに終了する
 * - 隠す場合は、押されたままのキーやボタンが残らないよう、ImGuiの入力状態を離した状態に戻す
 * - GameViewの外へ出したImGuiのウィンドウを、隠す場合は非表示にし、表示する場合は出し直す
 */
void Debugger::SetVisible(bool isVisible)
{
    if (mIsVisible == isVisible)
    {
        return;
    }
    mIsVisible = isVisible;

    if (!mIsInitialized)
    {
        return;
    }

    if (!isVisible)
    {
        // 隠している間はWindowsのメッセージをImGuiへ渡さないため（WindowManager::WndProc）、押している途中のキーを離した通知が届かない。
        // 再表示したときにキーが押されたままと扱われないよう、今の入力状態を離した状態にしておく。
        ImGuiIO& io = ImGui::GetIO();
        io.ClearInputKeys();
        io.ClearInputMouse();
    }

    // 隠している間はImGuiのフレームを回さないため、GameViewの外へ出したImGuiのウィンドウをImGui自身は閉じない。
    // 止まった絵のまま残らないよう、それらのWindowsのウィンドウを直接隠し、表示に戻すときに出し直す。
    const ImGuiViewport* mainViewport = ImGui::GetMainViewport();
    for (ImGuiViewport* viewport : ImGui::GetPlatformIO().Viewports)
    {
        // メインのViewportはImGuiを重ねているGameViewそのものなので、隠すとゲーム画面まで消えてしまう。
        if (viewport == mainViewport)
        {
            continue;
        }

        HWND viewportWindow = static_cast<HWND>(viewport->PlatformHandle);
        if (viewportWindow)
        {
            // 出し直すときにフォーカスを奪うと、F1を押した直後のキー入力がGameViewへ届かなくなるため、アクティブにせず表示する。
            ShowWindow(viewportWindow, isVisible ? SW_SHOWNOACTIVATE : SW_HIDE);
        }
    }
}

bool Debugger::IsIMGUITextInputActive() const
{
    // ImGuiのフレームを回していない間は、ImGuiの入力状態が最後に表示していたときのまま残っているため使わない。
    return IsFrameActive() && ImGui::GetIO().WantTextInput;
}

/**
 * @details
 * - ImGuiのフレームを回していなければ、使っていないとして終了する
 * - 操作中のウィンドウが、ImGuiを重ねたウィンドウでもImGuiの分離ウィンドウでもなければ、使っていないとして終了する
 * - ImGuiがマウスの入力を欲しがっているかを返す
 */
bool Debugger::IsIMGUIUsingMouse() const
{
    if (!IsFrameActive())
    {
        return false;
    }

    // ImGuiのWin32バックエンドは、ImGuiのウィンドウを操作しているときだけマウスの位置を更新する。
    // SceneViewなど別のウィンドウを操作している間は、最後にImGuiの上にあったマウス位置が残り、
    // WantCaptureMouseがtrueのままになって、SceneViewでシーンカメラを回せなくなる。
    // ImGuiが入力を受け取れないウィンドウを操作している間は、ImGuiはマウスを使っていないと判断する。
    const HWND foregroundWindow = ::GetForegroundWindow();
    if (foregroundWindow != mHostWindow && !ImGui::FindViewportByPlatformHandle(foregroundWindow))
    {
        return false;
    }

    return ImGui::GetIO().WantCaptureMouse;
}

void Debugger::SetMouseInputEnabled(bool isEnabled)
{
    if (!mIsInitialized)
    {
        return;
    }

    ImGuiIO& io = ImGui::GetIO();
    if (isEnabled)
    {
        io.ConfigFlags &= ~ImGuiConfigFlags_NoMouse;
    }
    else
    {
        io.ConfigFlags |= ImGuiConfigFlags_NoMouse;
    }
}

/** @brief GameViewの初回表示に使うエディタのパネル配置をまとめる */
namespace
{
    /**
     * @brief ゲーム画面の中央と右上を空け、シーン操作と各種設定のパネルをドッキングする
     * @param dockSpaceID GameView全体を覆うドッキング領域のID
     * @details
     * - 保存済みの配置があれば、ImGuiが復元した配置をそのまま使う
     * - 左側をSceneListとHierarchyに分け、下側にInspectorと設定用のタブを配置する
     */
    void SetupDefaultLayout(ImGuiID dockSpaceID)
    {
        // パネルをすべて切り離した配置もユーザーが保存できるため、分割の有無だけでは初回と判定できない。
        const ImGuiDockNode* root = ImGui::DockBuilderGetNode(dockSpaceID);
        if (!root || root->IsSplitNode() || ImGui::FindWindowSettingsByID(ImHashStr("SceneList")))
        {
            return;
        }

        // 画面サイズに合わせて領域を分け、プレイ中の照準と右上の操作ガイドにパネルが重ならないようにする。
        ImGuiID mainArea;
        const ImGuiID left = ImGui::DockBuilderSplitNode(dockSpaceID, ImGuiDir_Left, 0.20f, nullptr, &mainArea);
        ImGuiID hierarchy;
        const ImGuiID sceneList = ImGui::DockBuilderSplitNode(left, ImGuiDir_Up, 0.48f, nullptr, &hierarchy);
        const ImGuiID bottom = ImGui::DockBuilderSplitNode(mainArea, ImGuiDir_Down, 0.32f, nullptr, nullptr);
        ImGuiID settings;
        const ImGuiID inspector = ImGui::DockBuilderSplitNode(bottom, ImGuiDir_Right, 0.36f, nullptr, &settings);

        ImGui::DockBuilderDockWindow("SceneList", sceneList);
        ImGui::DockBuilderDockWindow("Hierarchy", hierarchy);
        ImGui::DockBuilderDockWindow("Inspector", inspector);
        // 設定パネルは表示言語が変わっても同じタブに復元できるよう、各Beginの「###」以降のIDを使う。
        ImGui::DockBuilderDockWindow("###Performance", settings);
        ImGui::DockBuilderDockWindow("###Sound Database", settings);
        ImGui::DockBuilderDockWindow("###LightSetting", settings);
        ImGui::DockBuilderDockWindow("###Shadow Settings", settings);
        ImGui::DockBuilderDockWindow("###PostProcess", settings);
        ImGui::DockBuilderFinish(dockSpaceID);
    }
}

/**
 * @details
 * - 初期化前・デバッグ表示が無効・F1で隠している間は、ImGuiのフレームを開始せずに終了する
 * - ImGuiのフレームを開始し、初回は保存済みの配置がなければ各パネルをドッキングする
 * - Gizmoのフレームを準備する
 * - Edit中ならCtrl+Sでシーンを保存する
 * - 負荷表示・音・ライト・影・ポストプロセスの設定ウィンドウと、Hierarchy・Inspectorを表示する
 */
void Debugger::BeginFrame(Renderer* gameRenderer, CameraComponent* viewCamera)
{
    // 隠している間はImGuiの処理そのものを省き、描画の負荷を減らす。
    if (!IsFrameActive())
    {
        return;
    }
    mIsFrameStarted = true;


    ImGui_ImplDX11_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();

    // ImGuiがNewFrameで保存済みの設定を読み込んだ後、各パネルを開く前に初期配置を決める。
    const ImGuiID dockSpaceID = ImGui::DockSpaceOverViewport(
        0, ImGui::GetMainViewport(), ImGuiDockNodeFlags_PassthruCentralNode);
    if (ImGui::GetFrameCount() == 1 && dockSpaceID != 0)
    {
        SetupDefaultLayout(dockSpaceID);
    }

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

    if (gameRenderer)
    {
        // ポストプロセスの設定はウィンドウごとのRendererが持つため、ImGuiを重ねているGameViewのRendererで編集する。
        gameRenderer->DrawPostProcessDebugWindow();
    }


    DebugDrawRay();

    ShowSceneObjList(SceneManager::GetInstance().GetCurrentScene()->GetRawCurrentSceneGameObjects(), viewCamera);
}

/**
 * @brief フレームの開始時の時間を伝える
 *
 */
void Debugger::RecordFrameStart()
{
    const std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();

    //前回のフレーム開始時刻と今回のフレーム開始時刻の差を計算
    if (mHasFrameTimestamp)
    {
        mLatestFrameTimeMs =  std::chrono::duration<float, std::milli>(now - mLastFrameTimestamp).count();
    }
    mLastFrameTimestamp = now;
    mHasFrameTimestamp = true;   //最初の呼び出しでは前回時刻がないため、mHasFrameTimestampがfalseになっており、時間の計算は行わない
}

/**
 * @brief Update処理にかかった時間を記録する
 *
 * @param[in] milliseconds Update処理時間（ミリ秒）
 */
void Debugger::RecordUpdateTime(float milliseconds)
{
    mLatestUpdateTimeMs = milliseconds;
}

void Debugger::RecordDrawTime(float drawMilliseconds, float presentWaitMilliseconds)
{
    mLatestDrawTimeMs = drawMilliseconds;
    mLatestPresentWaitTimeMs = presentWaitMilliseconds;

    // UpdateとDrawの時間は同じフレームのものとして、ここでまとめて履歴に確定させる。
    mFrameTimeHistory[mPerformanceHistoryOffset] = mLatestFrameTimeMs;
    mUpdateTimeHistory[mPerformanceHistoryOffset] = mLatestUpdateTimeMs;
    mDrawTimeHistory[mPerformanceHistoryOffset] = mLatestDrawTimeMs;
    mPresentWaitTimeHistory[mPerformanceHistoryOffset] = mLatestPresentWaitTimeMs;

    mPerformanceHistoryOffset =
        (mPerformanceHistoryOffset + 1) % PerformanceHistorySize;
    mPerformanceHistoryCount =
        (std::min)(mPerformanceHistoryCount + 1, PerformanceHistorySize);
}

/**
 * @details
 * - ウィンドウが折りたたまれている場合は、統計の集計と表示を省く
 * - 使用中のGPU名、FPS、フレーム時間とその内訳を表示する
 * - 垂直同期の有無とフレームレート上限を切り替えるUIを表示する
 * - 現在のシーンのGameObject数とComponent数を表示し、処理時間の履歴を共通の縦軸で描画する
 */
void Debugger::ShowPerformanceWindow()
{

    ImGui::SetNextWindowSize(ImVec2(430, 430), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("パフォーマンス###Performance"))
    {
        ImGui::End();
        return;
    }

    const float fps = mLatestFrameTimeMs > 0.0f ? 1000.0f / mLatestFrameTimeMs : 0.0f;    //1フレームに書かかれた時間をミリ秒で表した値です

    //履歴データから平均値を求める
    const auto average = [this](const std::array<float, PerformanceHistorySize>& history)
    {
        if (mPerformanceHistoryCount == 0)
        {
            return 0.0f;
        }

        //指定範囲を合計する
        const float total = std::accumulate
        (
            history.begin(),
            history.begin() + mPerformanceHistoryCount,
            0.0f
        );
        return total / static_cast<float>(mPerformanceHistoryCount); //平均を求める
    };


    const std::string& gpuName = Renderer::GetGPUName();
    ImGui::TextWrapped("使用中のGPU: %s", gpuName.empty() ? "不明" : gpuName.c_str());
    ImGui::Text("FPS: %.1f", fps);
    ImGui::Text("フレーム:  %.3f ms (平均 %.3f)", mLatestFrameTimeMs, average(mFrameTimeHistory));
    ImGui::Text("更新:      %.3f ms (平均 %.3f)", mLatestUpdateTimeMs, average(mUpdateTimeHistory));
    ImGui::Text("描画:      %.3f ms (平均 %.3f)", mLatestDrawTimeMs, average(mDrawTimeHistory));
    ImGui::Text("画面切り替えの待ち: %.3f ms (平均 %.3f)", mLatestPresentWaitTimeMs, average(mPresentWaitTimeHistory));
    ImGui::SetItemTooltip("画面の切り替え（Present）で待った時間。\n垂直同期の待ちのほか、GPUの描画が追いついていない場合の待ちも含む。\nCPUの処理に余裕があるほど長くなる。");

    ImGui::SeparatorText("フレームレート");
    bool isVSyncEnabled = FrameRateSettings::IsVSyncEnabled();
    if (ImGui::Checkbox("垂直同期", &isVSyncEnabled))
    {
        FrameRateSettings::SetVSyncEnabled(isVSyncEnabled);
    }
    ImGui::SetItemTooltip("有効ならモニターの画面更新に合わせて画面を切り替え、リフレッシュレートで頭打ちになる。\n最大FPSを測るときは無効にし、上限も「なし」にする。");

    const std::optional<int> frameRateLimit = FrameRateSettings::GetFrameRateLimit();
    const std::string limitPreview = frameRateLimit ? std::to_string(*frameRateLimit) + " FPS" : "なし";
    if (ImGui::BeginCombo("上限", limitPreview.c_str()))
    {
        if (ImGui::Selectable("なし", !frameRateLimit))
        {
            FrameRateSettings::SetFrameRateLimit(std::nullopt);
        }
        for (const int choice : FrameRateSettings::FrameRateLimitChoices)
        {
            const std::string label = std::to_string(choice) + " FPS";
            if (ImGui::Selectable(label.c_str(), frameRateLimit == choice))
            {
                FrameRateSettings::SetFrameRateLimit(choice);
            }
        }
        ImGui::EndCombo();
    }
    ImGui::SetItemTooltip("ゲームループが次のフレームまで待つ上限。\n垂直同期と両方あるときは、低い方で頭打ちになる。");

    const std::vector<GameObject*> objects = SceneManager::GetInstance().GetCurrentScene()->GetRawCurrentSceneGameObjects();
    size_t componentCount = 0;
    for (const GameObject* object : objects)
    {
        componentCount += object->mComponents.size();
    }

    ImGui::Separator();
    ImGui::Text("GameObject数: %zu", objects.size());    //ゲームオブジェクト数表示
    ImGui::Text("コンポーネント数: %zu", componentCount);    //コンポーネント数表示

    ImGui::SeparatorText("履歴 (直近180フレーム)");
    const float graphMax = (std::max)({
        16.67f,
        *std::max_element(mFrameTimeHistory.begin(), mFrameTimeHistory.end()),
        *std::max_element(mUpdateTimeHistory.begin(), mUpdateTimeHistory.end()),
        *std::max_element(mDrawTimeHistory.begin(), mDrawTimeHistory.end()),
        *std::max_element(mPresentWaitTimeHistory.begin(), mPresentWaitTimeHistory.end())
    });
    const int graphOffset = mPerformanceHistoryCount == PerformanceHistorySize
        ? static_cast<int>(mPerformanceHistoryOffset)
        : 0;

    // 履歴を同じ縦軸で描き、処理時間の内訳を見比べられるようにする。
    const auto plotHistory = [&](const char* label, const float* history)
    {
        ImGui::PlotLines(
            label,
            history,
            static_cast<int>(mPerformanceHistoryCount),
            graphOffset,
            nullptr,
            0.0f,
            graphMax,
            ImVec2(0.0f, 70.0f));
    };
    plotHistory("フレーム (ms)", mFrameTimeHistory.data());
    plotHistory("更新 (ms)", mUpdateTimeHistory.data());
    plotHistory("描画 (ms)", mDrawTimeHistory.data());
    plotHistory("画面切り替えの待ち (ms)", mPresentWaitTimeHistory.data());

    ImGui::End();
}

void Debugger::EndFrame()
{
    // BeginFrameでフレームを開始しなかった場合にRenderを呼ぶと、ImGuiのフレームの対応が崩れてassertで止まる。
    // 表示の切り替えがBeginFrameとEndFrameの間に起きても崩れないよう、表示状態ではなく開始したかどうかで判定する。
    if (!mIsFrameStarted)
    {
        return;
    }
    mIsFrameStarted = false;

    ImGui::Render();
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());

    // 画面外に飛び出したImGuiウィンドウを描画する
    ImGuiIO& io = ImGui::GetIO();
    if (io.ConfigFlags & ImGuiConfigFlags_ViewportsEnable)
    {
        // コンテキストのバックアップ（DirectXの現在の状態を保持するため）
        ID3D11DeviceContext* backupContext = nullptr;

        ImGui::UpdatePlatformWindows();
        ImGui::RenderPlatformWindowsDefault();
    }
}


/**
 * @details
 * - ヒエラルキーとInspector（選択中のオブジェクトのGizmoを含む）を表示する
 * - Edit中・Pause中は、GameViewを左クリックした位置に映っているオブジェクトを選択する
 * - Fキーかヒエラルキーのダブルクリックで要求されていれば、選択中のオブジェクトへシーンカメラを寄せる
 */
void Debugger::ShowSceneObjList(const std::vector<GameObject*>& objects, CameraComponent* viewCamera)
{

    if (!mIsInitialized)
    {
        return;
    }

    // Gizmoを描かないフレームに前のフレームの判定が残らないよう、Inspectorの表示より前に戻しておく。
    mIsMouseOverGizmo = false;

    ShowHierarchy(objects);
    ShowInspector(viewCamera);

    // クリックがGizmoの上かどうかはGizmoを描いた後でないと分からないため、Inspectorの表示より後に判定する。
    // Play中はゲームカメラを映していて、左クリックもゲームの操作に使うため選択しない。
    if (!SceneManager::GetInstance().IsSimulationRunning())
    {
        SelectObjectAtCursor(objects, viewCamera);
    }

    // シーンカメラを映している間は、Unityと同じくFキーで選択中のオブジェクトへ寄せる。
    // 名前などの入力中に文字のFで視点が飛ばないよう、テキスト入力中は受け付けない。
    // Play中はプレイヤーの操作のキーと重なり、映していないシーンカメラを動かしても意味が無いため受け付けない。
    if (mSelectedObject && !ImGui::GetIO().WantTextInput &&
        !SceneManager::GetInstance().IsSimulationRunning() && DebugInput::GetKeyTrigger(VK_F))
    {
        mFocusRequestObject = mSelectedObject;
    }

    if (mFocusRequestObject)
    {
        FocusSceneCamera(mFocusRequestObject, viewCamera);
        mFocusRequestObject = nullptr;
    }
}

/**
 * @brief オブジェクトと子孫の見た目と当たり判定を包むワールド空間の範囲を広げる
 * @param object 範囲に含めるオブジェクト
 * @param boundsMin 範囲の最小座標。hasBoundsがfalseの間は未使用
 * @param boundsMax 範囲の最大座標。hasBoundsがfalseの間は未使用
 * @param hasBounds 範囲に1点以上含めた場合true
 */
static void AccumulateFocusBounds(GameObject* object, Vector3& boundsMin, Vector3& boundsMax, bool& hasBounds)
{
    if (!object->IsActive() || object->GetSpace() != GameObjectSpace::World)
    {
        return;
    }

    auto addPoint = [&](const Vector3& point)
    {
        boundsMin = hasBounds ? Vector3::Min(boundsMin, point) : point;
        boundsMax = hasBounds ? Vector3::Max(boundsMax, point) : point;
        hasBounds = true;
    };

    Transform* transform = object->GetTransform();
    if (MeshRenderer* meshRenderer = object->GetComponent<MeshRenderer>())
    {
        const std::shared_ptr<StaticMesh> mesh = meshRenderer->GetStaticMesh();
        if (mesh && mesh->GetBounds().isValid)
        {
            // メッシュの範囲はローカル空間なので、回転・拡大後も包めるよう8頂点をワールドへ移してから広げる。
            const MeshBounds& bounds = mesh->GetBounds();
            const Matrix& world = transform->GetWorldMatrix();
            for (int corner = 0; corner < 8; ++corner)
            {
                const Vector3 local(
                    (corner & 1) ? bounds.max.x : bounds.min.x,
                    (corner & 2) ? bounds.max.y : bounds.min.y,
                    (corner & 4) ? bounds.max.z : bounds.min.z);
                addPoint(Vector3::Transform(local, world));
            }
        }
    }

    // 見た目の無いトリガーなども映せるよう、BoxColliderの範囲も含める。
    if (BoxCollider* box = object->GetComponent<BoxCollider>())
    {
        DirectX::XMFLOAT3 corners[DirectX::BoundingOrientedBox::CORNER_COUNT];
        box->GetWorldBox().GetCorners(corners);
        for (const DirectX::XMFLOAT3& corner : corners)
        {
            addPoint(Vector3(corner));
        }
    }

    for (GameObject* child : object->GetChildren())
    {
        AccumulateFocusBounds(child, boundsMin, boundsMax, hasBounds);
    }
}

void Debugger::FocusSceneCamera(GameObject* target, CameraComponent* viewCamera)
{
    if (!target || !viewCamera)
    {
        return;
    }

    // 敵視点の間はカメラを動かしても画面に反映されず、解除後に意図しない位置へ飛んでしまうため寄せない。
    if (viewCamera->HasViewOverride())
    {
        return;
    }

    SceneCameraController* controller = viewCamera->GetOwner()->GetComponent<SceneCameraController>();
    // UIオブジェクトは画面座標で配置されており、ワールド空間のカメラで寄る位置が無い。
    if (!controller || target->GetSpace() != GameObjectSpace::World)
    {
        return;
    }

    Vector3 boundsMin;
    Vector3 boundsMax;
    bool hasBounds = false;
    AccumulateFocusBounds(target, boundsMin, boundsMax, hasBounds);

    // 見た目も当たり判定も無い空のオブジェクトは、位置だけを中心に一定の範囲を映す。
    constexpr float EmptyObjectRadius = 2.0f;
    const Vector3 center = hasBounds ? (boundsMin + boundsMax) * 0.5f : target->GetTransform()->GetWorldPosition();
    const float radius = hasBounds ? (std::max)((boundsMax - boundsMin).Length() * 0.5f, 0.1f) : EmptyObjectRadius;
    controller->FocusOn(center, radius);
}

/**
 * @details
 * - 左ボタンが押された瞬間で、ImGuiのウィンドウとGizmoの上でなければ処理を続ける
 * - マウス位置をGameView内のピクセル座標にし、GameViewの外なら終了する
 * - クリック位置を通る、画面を映しているカメラからのレイを作る
 * - レイが最初に当たるメッシュを持つオブジェクトを選択する。何にも当たらなければ選択を外す
 */
void Debugger::SelectObjectAtCursor(const std::vector<GameObject*>& objects, CameraComponent* viewCamera)
{
    if (!viewCamera || !ImGui::IsMouseClicked(ImGuiMouseButton_Left))
    {
        return;
    }

    ImGuiIO& io = ImGui::GetIO();
    // ImGuiのウィンドウの上のクリックはImGuiの操作なので、奥のオブジェクトを選ばない。
    // Gizmoの上のクリックはGizmoを掴む操作なので、選択を変えるとGizmoが別のオブジェクトへ移ってしまう。
    if (io.WantCaptureMouse || mIsMouseOverGizmo || ImGuizmo::IsUsing())
    {
        return;
    }

    // GizmoのSetRectと同じく、メインビューポート（GameViewのクライアント領域）を画面として扱う。
    // マルチビューポートではマウス位置がデスクトップ座標になるため、ビューポートの左上を引いてGameView内の位置にする。
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    const Vector2 screenPosition(io.MousePos.x - viewport->Pos.x, io.MousePos.y - viewport->Pos.y);
    const Vector2 screenSize(viewport->Size.x, viewport->Size.y);
    if (screenPosition.x < 0.0f || screenPosition.y < 0.0f ||
        screenPosition.x >= screenSize.x || screenPosition.y >= screenSize.y)
    {
        return;
    }

    // 敵視点の表示中もビュー行列はその視点に差し替わっているため、画面に映っている物を選べる。
    const std::optional<Physics::Ray> ray = EditorPicking::MakeRayFromScreen(
        viewCamera->GetViewMatrix(), viewCamera->GetProjectionMatrix(), screenPosition, screenSize);
    if (!ray)
    {
        return;
    }

    // Unityと同じく、何も映っていない所をクリックしたら選択を外す。
    mSelectedObject = EditorPicking::PickObject(objects, *ray);
}

/**
 * @brief ヒエラルキーと、Edit中だけ使用できるプレハブ生成操作を表示する
 * @param objects 表示するシーンのオブジェクト一覧
 */
void Debugger::ShowHierarchy(const std::vector<GameObject*>& objects)
{
    ImGui::Begin("Hierarchy");


    for (GameObject* const& obj : objects)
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

    mPrefabEditorPanel.DrawPrefabList(mSelectedObject);

    ImGui::End();
}


void Debugger::DrawObjectTree(GameObject* obj)
{
    const std::vector<GameObject*>& children = obj->GetChildren();

    ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_OpenOnArrow;

    // 選択中のオブジェクトを強調表示
    if (mSelectedObject == obj)
        flags |= ImGuiTreeNodeFlags_Selected;

    // 子がいないのは末端ノード（矢印を表示しない）
    if (children.empty())
        flags |= ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen;

    ImGui::PushID((void*)obj);// 同名オブジェクトが複数いてもIDを区別する

    bool isOpen = ImGui::TreeNodeEx(obj->GetName().c_str(), flags);

    // クリックで選択
    if (ImGui::IsItemClicked())
    {
        mSelectedObject = obj;
    }

    // Unityと同じく、ダブルクリックしたオブジェクトへシーンカメラを寄せる。
    // カメラの参照はこの関数に無いため要求だけ記録し、ShowSceneObjListでまとめて処理する。
    if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
    {
        mSelectedObject = obj;
        mFocusRequestObject = obj;
    }

    if (isOpen && !children.empty())
    {
        for (GameObject* const& child : children)
        {
            DrawObjectTree(child);
        }
        ImGui::TreePop();
    }

    ImGui::PopID();
}


/**
 * @brief 選択中のオブジェクトの設定と、所属するプレハブの保存・更新操作を表示する
 * @param viewCamera ギズモの表示に使う、今映しているカメラ。nullptrならギズモを表示しない
 */
void Debugger::ShowInspector(CameraComponent* viewCamera)
{
    ImGui::Begin("Inspector");

    if (mSelectedObject != nullptr && mSelectedObject->IsDestroyed())
    {
        mSelectedObject = nullptr;
    }

    if (mSelectedObject == nullptr)
    {
        mPrefabEditorPanel.DrawInspector(mSelectedObject);
        ImGui::Text("No object selected");
        ImGui::End();
        return;
    }

    // オブジェクト名表示
    ImGui::Text("Name: %s", mSelectedObject->GetName().c_str());
    ImGui::Separator();

    // ゲームオブジェクトのデバッグ
    mSelectedObject->DebugGameObject();

    // Inspector描画中にvectorから削除するとイテレータが無効になるため、
    // 削除対象を記録して一覧の描画後に削除する。
    Component* componentToRemove = nullptr;

    // コンポーネントのデバッグ
    for (std::unique_ptr<Component>& component : mSelectedObject->mComponents)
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
        bool isComponentEnabled = component->IsEnabled();
        if (ImGui::Checkbox("##ComponentEnabled", &isComponentEnabled))
        {
            component->SetEnabled(isComponentEnabled);
        }
        ImGui::SameLine();

        const char* title = component->GetInspectorTitle();
        if (isSpatialComponent)
        {
            isOpen = ImGui::CollapsingHeader(title);
        }
        //Transform系以外なら閉じるための「×」を表示
        else
        {
            isOpen = ImGui::CollapsingHeader(title, &keepComponent);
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
        mSelectedObject->RemoveComponent(componentToRemove);
    }

  
    // コンポーネント追加
    ImGui::Separator();
    AddComponentOnGUI(mSelectedObject);


    Transform* transform = mSelectedObject->GetComponent<Transform>();
    if (transform)
    {
        if (viewCamera)
        {
            Matrix view = viewCamera->GetViewMatrix();
            Matrix proj = viewCamera->GetProjectionMatrix();
            DrawTransformGizmo(*transform, view, proj);
        }
    }

    mPrefabEditorPanel.DrawInspector(mSelectedObject);
    ImGui::End();
}


/** @brief 現在の状態と許可された遷移を表示し、操作結果をフレーム末尾へ予約する */
void Debugger::ShowCurrentSceneName()
{
    if (!mIsInitialized)
    {
        return;
    }

    ImGui::Begin("SceneList");

    SceneManager& sceneManager = SceneManager::GetInstance();
    ImGui::Text("Current Scene: %s",EnumUtility::GetName(sceneManager.GetCurrentSceneName()));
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
		ImGui::SameLine();
		// F3と同じ切り替え。Play中はどちらのカメラでもゲームが進んで見分けにくいため、今どちらを映しているかをボタン名で示す。
		if (mIsSceneCameraInPlay)
		{
			if (ImGui::Button("Game Camera (F3)")) mIsSceneCameraInPlay = false;
		}
		else
		{
			if (ImGui::Button("Scene Camera (F3)")) mIsSceneCameraInPlay = true;
		}
		break;
	case EditorState::Pause:
		ImGui::TextUnformatted("Mode: Pause");
		if (ImGui::Button("Resume")) sceneManager.RequestResumePlayMode();
		ImGui::SameLine();
		if (ImGui::Button("Stop")) sceneManager.RequestStopPlayMode();
		break;
	}
	bool debugDrawEnabled = DebugDrawSettings::IsEnabled();
	if (ImGui::Checkbox("Debug Draw", &debugDrawEnabled))
	{
		DebugDrawSettings::SetEnabled(debugDrawEnabled);
	}
	ShowDebugViewSettings();
    ImGui::Separator();

    if (ImGui::Button("DebugScene"))
    {
       sceneManager.RequestChangeScene(SceneName::DebugScene);
    }
    else if (ImGui::Button("Title"))
    {
        sceneManager.RequestChangeScene(SceneName::Title);

    }
    else if (ImGui::Button("AlphaScene"))
    {
        sceneManager.RequestChangeScene(SceneName::AlphaScene);
    }
    else if (ImGui::Button("ParticleScene"))
    {
        sceneManager.RequestChangeScene(SceneName::ParticleScene);
    }
    else if (ImGui::Button("NPCTestScene"))
    {
        sceneManager.RequestChangeScene(SceneName::NPCTestScene);
    }
    else if (ImGui::Button("LoadingScene"))
    {
       // sceneManager.RequestChangeScene(SceneName::LoadingScene);
    }

    ImGui::End();
}

void Debugger::ShowDebugViewSettings()
{
    constexpr DebugView Views[] = { DebugView::Scene, DebugView::Game };
    constexpr int ViewCount = IM_ARRAYSIZE(Views);
    constexpr ImGuiTableFlags TableFlags = ImGuiTableFlags_Borders | ImGuiTableFlags_SizingFixedFit;

    // 全体スイッチがOFFの間はどのビューにも描画されないため、編集しても反映されないことを見た目で示す。
    ImGui::BeginDisabled(!DebugDrawSettings::IsEnabled());
    if (ImGui::BeginTable("DebugViewSettings", 1 + ViewCount, TableFlags))
    {
        ImGui::TableSetupColumn("Category");
        for (DebugView view : Views)
        {
            ImGui::TableSetupColumn(EnumUtility::GetName(view));
        }
        ImGui::TableHeadersRow();

        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(0);
        ImGui::TextUnformatted("Visible");
        for (DebugView view : Views)
        {
            ImGui::TableNextColumn();
            // 各列に同じラベルのチェックボックスが並ぶため、ビューごとにIDを分ける。
            ImGui::PushID(static_cast<int>(view));
            bool viewEnabled = DebugDrawSettings::IsViewEnabled(view);
            if (ImGui::Checkbox("##Visible", &viewEnabled))
            {
                DebugDrawSettings::SetViewEnabled(view, viewEnabled);
            }
            ImGui::PopID();
        }

        for (const DebugDrawCategory category : EnumUtility::GetValues<DebugDrawCategory>())
        {
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::TextUnformatted(EnumUtility::GetName(category));

            for (DebugView view : Views)
            {
                ImGui::TableNextColumn();
                ImGui::PushID(static_cast<int>(view));
                ImGui::PushID(static_cast<int>(category));
                // ビュー自体が非表示の間はカテゴリを切り替えても反映されないため操作不可にするが、
                // 再表示時に元の組み合わせへ戻れるよう値は保持する。
                ImGui::BeginDisabled(!DebugDrawSettings::IsViewEnabled(view));
                bool categoryEnabled = DebugDrawSettings::IsCategoryEnabled(view, category);
                if (ImGui::Checkbox("##Category", &categoryEnabled))
                {
                    DebugDrawSettings::SetCategoryEnabled(view, category, categoryEnabled);
                }
                ImGui::EndDisabled();
                ImGui::PopID();
                ImGui::PopID();
            }
        }

        ImGui::EndTable();
    }
    ImGui::EndDisabled();
}

//GUI上からゲームオブジェクトを生成する
void Debugger::GenerateGameObject()
{

    static char genObjName[64] = "";
    static GameObjectSpace selectedSpace = GameObjectSpace::World;

    if (ImGui::BeginCombo(
        "Object Type",
        EnumUtility::GetName(selectedSpace)))
    {
        for (const GameObjectSpace space : EnumUtility::GetValues<GameObjectSpace>())
        {
            const bool isSelected = selectedSpace == space;

            if (ImGui::Selectable(
                EnumUtility::GetName(space),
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
    const std::vector<std::string> names = ComponentFactory::GetRegisteredTypeNames();
    if (names.empty()) return;
    //先頭コンポーネントの名前を取得
    static std::string currentSelected = names.front();

    if (ImGui::BeginCombo("Select AddCompoent", currentSelected.c_str()))
    {
        //選択できるコンポーネントを表示
        for (const std::string& name : names)
        {
            bool isSelected = (currentSelected == name);
            //ユーザーの選択判定
            if (ImGui::Selectable(name.c_str(), isSelected))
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
    if (!mIsInitialized)
    {
        return;
    }

    /* for (std::size_t i = 0; i < Physics2D::s_DebugLines.size(); ++i)
    {
        LineRenderer::DrawLine(Physics2D::s_DebugLines[i].start, Physics2D::s_DebugLines[i].end, Physics2D::s_DebugLines[i].color);
    }
    Physics2D::s_DebugLines.clear();*/
}


/**
 * @brief 選択中のTransformにギズモを表示し、操作結果をローカル姿勢として書き戻す
 * @param transform 操作するTransform
 * @param viewMatrix 今映しているカメラのビュー行列
 * @param projMatrix 今映しているカメラの射影行列
 */
void Debugger::DrawTransformGizmo(Transform& transform, const DirectX::XMMATRIX& viewMatrix, const DirectX::XMMATRIX& projMatrix)
{
    // 1. ギズモは画面上の見た目の位置に出す必要があるため、親子合成済みのワールド行列を使う。
    //    ローカル行列を渡すと、子オブジェクトでは親の位置・回転・拡大率の分だけずれて表示される。
    const Matrix worldMatrix = transform.GetWorldMatrix();

    // SimpleMath（行ベクトル・行優先）とImGuizmo（列ベクトル・列優先）はメモリ上の並びが一致するため、転置せずに渡す。
    Matrix gizmoWorld = worldMatrix;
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

    // Unityと同じショートカットでギズモの操作モードを切り替える。
    // Play中はW・Eがプレイヤーの移動などと重なり、歩くたびにモードが変わってしまうため受け付けない。
    if (!SceneManager::GetInstance().IsSimulationRunning())
    {
        if (DebugInput::GetKeyTrigger(VK_W))
        {
            currentOp = ImGuizmo::TRANSLATE;
        }
        if (DebugInput::GetKeyTrigger(VK_E))
        {
            currentOp = ImGuizmo::ROTATE;
        }
        if (DebugInput::GetKeyTrigger(VK_R))
        {
            currentOp = ImGuizmo::SCALE;
        }
    }

    ImGuizmo::Manipulate(floatView, floatProj, currentOp, currentMode, floatWorld);

    // ImGuizmo::IsOverはGizmoを描かないフレームでも、最後に描いたGizmoの位置で判定してしまうため、描いたこのフレームの結果だけを残す。
    mIsMouseOverGizmo = ImGuizmo::IsOver();

    // 4. マウス操作をTransformに書き戻す
    if (ImGuizmo::IsUsing())
    {
        // ギズモが返すのはワールド行列なので、Transformが保持するローカル姿勢へ戻す。
        // 行ベクトル規約では world = local * parentWorld のため、右から親のワールド行列の逆行列を掛ける。
        Matrix newWorld;
        memcpy(&newWorld, floatWorld, sizeof(float) * 16);
        Matrix newLocal = newWorld;
        if (Transform* parent = transform.GetParent())
        {
            newLocal = newWorld * parent->GetWorldMatrix().Invert();
        }

        // ImGuizmoが分解するオイラー角はTransformの回転順と異なり、複数軸の回転で姿勢がずれるため、
        // オイラー角を経由せずクォータニオンへ分解して設定する。
        Vector3 newScale;
        Quaternion newRotation;
        Vector3 newPosition;
        // 回転した親が軸ごとに異なる拡大率を持つと、ローカル行列がせん断を含み分解できない。
        // その場合は誤った姿勢を書き込まず、操作前の値を保つ。
        if (newLocal.Decompose(newScale, newRotation, newPosition))
        {
            transform.SetLocalPosition(newPosition);
            transform.SetLocalScale(newScale);
            transform.SetLocalRotation(newRotation);
        }
    }
}
