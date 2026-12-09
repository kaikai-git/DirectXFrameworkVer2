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
    void Init(HWND hWnd, ID3D11Device* device, ID3D11DeviceContext* context);
    void Uninit();	//ImGuiのWin32・DirectX11バックエンドとContextを安全に終了する
    HWND GetHostWindow() const { return mHostWindow; }
    bool IsHostWindow(HWND hWnd) const { return mHostWindow != nullptr && mHostWindow == hWnd; }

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
	void ClearSelection() { mSelectedObject = nullptr; }
	void ClearSelectionIfMatches(const GameObject* object) { if (mSelectedObject == object) mSelectedObject = nullptr; }
    void GenerateGameObject();

    void AddComponentOnGUI(GameObject* gameObject );

    void DebugDrawRay();
    void DrawTransformGizmo(Transform& transform, const DirectX::XMMATRIX& viewMatrix, const DirectX::XMMATRIX& projMatrix);

    // CPU負荷計測
    void RecordFrameStart();
    void RecordUpdateTime(float milliseconds);
    /**
     * @brief 描画にかかった時間を記録し、このフレームの計測を履歴に確定させる
     * @param drawMilliseconds 画面の切り替えを待った時間を除いた、描画処理の時間（ミリ秒）
     * @param presentWaitMilliseconds 垂直同期で画面の切り替えを待った時間（ミリ秒）
     */
    void RecordDrawTime(float drawMilliseconds, float presentWaitMilliseconds);

    bool mIsDebug = true;


private:
    Debugger();
    ~Debugger();

    // 初期化しているかどうかのフラグ
    bool mIsInitialized;
    HWND mHostWindow = nullptr;

    GameObject* mSelectedObject = nullptr; // 選択中のオブジェクト
    GameObject* mFocusRequestObject = nullptr; // このフレームにSceneViewのカメラを寄せる対象。処理後はすぐ空に戻す

    /**
     * @brief 対象とその子孫の見た目が画面に収まる位置へ、SceneViewのカメラを移動する
     * @param target 映すオブジェクト
     * @param sceneCamera 移動するSceneViewのカメラ。SceneCameraControllerを持たない場合は何もしない
     */
    void FocusSceneCamera(GameObject* target, CameraComponent* sceneCamera);
    void ShowHierarchy(const std::vector<GameObject*>& objects);
    void ShowInspector(CameraComponent* sceneCamera);
    PrefabEditorPanel mPrefabEditorPanel;
    /** @brief 使用中のGPU名と、シーンの処理負荷を確認するための統計を表示する */
    void ShowPerformanceWindow();
    /**
     * @brief Scene/Gameの列で、ビューごとのデバッグ表示とカテゴリ別の表示を切り替える
     */
    void ShowDebugViewSettings();
    void DrawObjectTree(GameObject* obj); // 再帰関数

    static constexpr size_t PerformanceHistorySize = 180;
    std::array<float, PerformanceHistorySize> mFrameTimeHistory{};
    std::array<float, PerformanceHistorySize> mUpdateTimeHistory{};
    std::array<float, PerformanceHistorySize> mDrawTimeHistory{};
    std::array<float, PerformanceHistorySize> mPresentWaitTimeHistory{};
    size_t mPerformanceHistoryOffset = 0;    //パフォーマンス履歴をリングバッファとして管理するための変数
    size_t mPerformanceHistoryCount = 0;     //履歴が保存されている件数
    float mLatestFrameTimeMs = 0.0f;         //直近１フレームにかかった時間を保存する変数
    float mLatestUpdateTimeMs = 0.0f;        //更新1フレームにかかった時間
    float mLatestDrawTimeMs = 0.0f;          //描画1フレームにかかった時間。画面の切り替えを待った時間は含まない
    // 垂直同期で画面の切り替えを待った時間。処理に余裕があるほど長くなるため、描画の時間とは分けて持つ。
    float mLatestPresentWaitTimeMs = 0.0f;
    bool mHasFrameTimestamp = false;
    std::chrono::steady_clock::time_point mLastFrameTimestamp;
};

