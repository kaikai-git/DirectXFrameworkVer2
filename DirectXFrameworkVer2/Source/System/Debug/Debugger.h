#pragma once
#include <Windows.h>
#include <d3d11.h>
#include <wrl/client.h>
#include <DirectXMath.h>
#include "imgui.h"
#include "imgui_impl_win32.h"
#include "imgui_impl_dx11.h"
#include <array>
#include <chrono>
#include <string>
#include <vector>
#include "Transform.h"

using Microsoft::WRL::ComPtr;

class GameObject;
class Renderer;

class Debugger
{
public:
    static Debugger& GetInstance()
    {
        static Debugger instance;
        return instance;
    }

    // 初期化
    void Initialize(HWND hWnd, ComPtr<ID3D11Device> device, ComPtr<ID3D11DeviceContext> context);
    void Shutdown();	//ImGuiのWin32・DirectX11バックエンドとContextを安全に終了する
    void SetActiveWindow(HWND hWnd);
    HWND GetActiveWindow() const { return activeWindow; }
    bool IsActiveWindow(HWND hWnd) const { return activeWindow == hWnd; }

    // 描画開始前の処理
    void BeginFrame(Renderer* renderer);

    // 描画終了後の処理
    void EndFrame();

    void ShowSceneObjList(const	std::vector<GameObject*>m_Objects);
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
    HWND activeWindow = nullptr;

    GameObject* selectedObject = nullptr; // 選択中のオブジェクト
    void ShowHierarchy(const std::vector<GameObject*>& objects);
    void ShowInspector();
    void ShowPrefabInspector();
    void SaveSelectedPrefab();
    std::vector<std::string> prefabNames;
    bool hasLoadedPrefabNames = false;
    std::string prefabSelectionUuid;
    std::string prefabMessage;
    std::string prefabInspectorPrefabName;
    bool prefabInspectorPrefabFileExists = false;
    std::string prefabDeleteName;
    size_t prefabDeleteInstanceCount = 0;
    char prefabNameBuffer[256]{};
    int prefabAction = 0;
    void ShowPerformanceWindow();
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

