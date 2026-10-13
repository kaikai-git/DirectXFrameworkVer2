#pragma once
#include <Windows.h>
#include <d3d11.h>
#include <DirectXMath.h>
#include "imgui.h"
#include "imgui_impl_win32.h"
#include "imgui_impl_dx11.h"
#include <array>
#include <chrono>
#include <string>
#include <vector>
#include "Transform.h"
#include "System/Debug/PrefabEditorPanel.h"

class GameObject;
class Renderer;
class CameraComponent;

class Debugger
{
public:
    static Debugger& GetInstance()
    {
        static Debugger instance;
        return instance;
    }

    /**
     * @brief SceneViewをホストウィンドウとしてImGuiを初期化する
     * @param hWnd ImGuiを表示するSceneViewのウィンドウハンドル
     * @param device 全ウィンドウで共有するDirectXデバイス
     * @param context 全ウィンドウで共有するDirectXコンテキスト
     */
    void Initialize(HWND hWnd, ID3D11Device* device, ID3D11DeviceContext* context);
    void Shutdown();	//ImGuiのWin32・DirectX11バックエンドとContextを安全に終了する
    HWND GetHostWindow() const { return hostWindow; }
    bool IsHostWindow(HWND hWnd) const { return hostWindow != nullptr && hostWindow == hWnd; }

    /**
     * @brief SceneView用のImGuiフレームを開始し、GameView設定とSceneViewカメラでデバッグ表示する
     * @param gameRenderer GameViewのポストプロセス設定を編集するRenderer。存在しない場合はnullptr
     * @param sceneCamera SceneViewで使用するカメラ。存在しない場合はギズモを表示しない
     */
    void BeginFrame(Renderer* gameRenderer, CameraComponent* sceneCamera);

    // 描画終了後の処理
    void EndFrame();

    /**
     * @brief ヒエラルキーとInspectorを表示し、ギズモへSceneViewのカメラを渡す
     * @param objects 表示するシーンオブジェクト
     * @param sceneCamera ギズモの表示に使うSceneViewのカメラ。nullptrならギズモを表示しない
     */
    void ShowSceneObjList(const std::vector<GameObject*>& objects, CameraComponent* sceneCamera);
    void ShowCurrentSceneName();
	void ClearSelection() { selectedObject = nullptr; }
	void ClearSelectionIfMatches(const GameObject* object) { if (selectedObject == object) selectedObject = nullptr; }
    void GenerateGameObject();

    void AddComponentOnGUI(GameObject* gameObject );

    void DebugDrawRay();
    void DrawTransformGizmo(Transform& transform, const DirectX::XMMATRIX& viewMatrix, const DirectX::XMMATRIX& projMatrix);

    // CPU負荷計測
    void RecordFrameStart();
    void RecordUpdateTime(float milliseconds);
    void RecordDrawTime(float milliseconds);

    bool isDebug = true;


private:
    Debugger();
    ~Debugger();

    // 初期化しているかどうかのフラグ
    bool isInitialized;
    HWND hostWindow = nullptr;

    GameObject* selectedObject = nullptr; // 選択中のオブジェクト
    GameObject* focusRequestObject = nullptr; // このフレームにSceneViewのカメラを寄せる対象。処理後はすぐ空に戻す

    /**
     * @brief 対象とその子孫の見た目が画面に収まる位置へ、SceneViewのカメラを移動する
     * @param target 映すオブジェクト
     * @param sceneCamera 移動するSceneViewのカメラ。SceneCameraControllerを持たない場合は何もしない
     */
    void FocusSceneCamera(GameObject* target, CameraComponent* sceneCamera);
    void ShowHierarchy(const std::vector<GameObject*>& objects);
    void ShowInspector(CameraComponent* sceneCamera);
    PrefabEditorPanel prefabEditorPanel;
    void ShowPerformanceWindow();
    /**
     * @brief Scene/Gameの列で、ビューごとのデバッグ表示とカテゴリ別の表示を切り替える
     */
    void ShowDebugViewSettings();
    void DrawObjectTree(GameObject* obj); // 再帰関数

    static constexpr size_t PerformanceHistorySize = 180;
    std::array<float, PerformanceHistorySize> frameTimeHistory{};
    std::array<float, PerformanceHistorySize> updateTimeHistory{};
    std::array<float, PerformanceHistorySize> drawTimeHistory{};
    size_t performanceHistoryOffset = 0;    //パフォーマンス履歴をリングバッファとして管理するための変数
    size_t performanceHistoryCount = 0;     //履歴が保存されている件数
    float latestFrameTimeMs = 0.0f;         //直近１フレームにかかった時間を保存する変数
    float latestUpdateTimeMs = 0.0f;        //更新1フレームにかかった時間
    float latestDrawTimeMs = 0.0f;          //描画1フレームにかかった時間
    bool hasFrameTimestamp = false;
    std::chrono::steady_clock::time_point lastFrameTimestamp;
};

