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

/**
 * @brief エディタのGUI（ImGui）を受け持つ
 *
 * Hierarchy・Inspector・Gizmo・負荷表示などのウィンドウを、指定したウィンドウにImGuiで重ねて表示する。
 * 表示の切り替えと、ゲームの操作とImGuiの操作が重ならないための入力状態の問い合わせも受け持つ。
 */
class Debugger
{
public:
    static Debugger& GetInstance()
    {
        static Debugger instance;
        return instance;
    }

    /**
     * @brief 指定したウィンドウにImGuiを重ねて表示できるよう初期化する
     * @param hWnd ImGuiを重ねるウィンドウのハンドル
     * @param device 全ウィンドウで共有するDirectXデバイス
     * @param context 全ウィンドウで共有するDirectXコンテキスト
     */
    void Init(HWND hWnd, ID3D11Device* device, ID3D11DeviceContext* context);
    void Uninit();	//ImGuiのWin32・DirectX11バックエンドとContextを安全に終了する
    HWND GetHostWindow() const { return mHostWindow; }
    bool IsHostWindow(HWND hWnd) const { return mHostWindow != nullptr && mHostWindow == hWnd; }

    /**
     * @brief ImGuiを表示しているかを返す
     * @return 表示している場合はtrue。F1で隠している間はfalse
     */
    bool IsVisible() const { return mIsVisible; }

    /**
     * @brief ImGuiの表示と非表示を切り替える。GameViewの外へ出したImGuiのウィンドウもまとめて切り替わる
     * @param isVisible 表示する場合はtrue
     */
    void SetVisible(bool isVisible);

    /**
     * @brief Play中に、ゲームカメラの代わりにシーンカメラを映すよう指定されているかを返す
     * @return F3またはSceneListのボタンでシーンカメラへ切り替えている場合はtrue
     */
    bool IsSceneCameraInPlay() const { return mIsSceneCameraInPlay; }

    /**
     * @brief Play中に映すカメラを、シーンカメラとゲームカメラで切り替える。Edit中・Pause中の表示には影響しない
     * @param isSceneCamera シーンカメラを映す場合はtrue
     */
    void SetSceneCameraInPlay(bool isSceneCamera) { mIsSceneCameraInPlay = isSceneCamera; }

    /**
     * @brief ImGuiのテキスト入力欄へ文字を入力している最中かを返す
     * @return ImGuiを表示していて、入力欄が文字を受け付けている場合はtrue
     */
    bool IsIMGUITextInputActive() const;

    /**
     * @brief ImGuiがマウスを使っているかを返す
     * @return ImGuiを表示していて、ImGuiのウィンドウの上にマウスがあるか、ImGuiの項目をドラッグしている場合はtrue。
     *         SceneViewなど、ImGuiを重ねていないウィンドウを操作している間はfalse
     */
    bool IsIMGUIUsingMouse() const;

    /**
     * @brief ImGuiにマウスの入力を使わせるかを設定する
     * @param isEnabled 使わせる場合はtrue
     */
    void SetMouseInputEnabled(bool isEnabled);

    /**
     * @brief ImGuiのフレームを開始し、エディタの各ウィンドウを表示する
     * @param gameRenderer ポストプロセスの設定を編集するRenderer。存在しない場合はnullptr
     * @param viewCamera ImGuiを重ねるウィンドウが今映しているカメラ。存在しない場合はギズモを表示しない
     */
    void BeginFrame(Renderer* gameRenderer, CameraComponent* viewCamera);

    // 描画終了後の処理
    void EndFrame();

    /**
     * @brief ヒエラルキーとInspectorを表示し、Edit中・Pause中はGameViewのクリックでもオブジェクトを選択できるようにする
     * @param objects 表示するシーンオブジェクト
     * @param viewCamera ギズモの表示とクリック位置の判定に使う、今映しているカメラ。nullptrならどちらも行わない
     */
    void ShowSceneObjList(const std::vector<GameObject*>& objects, CameraComponent* viewCamera);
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
     * @param presentWaitMilliseconds 画面の切り替え（Present）で、垂直同期やGPUの描画を待った時間（ミリ秒）
     */
    void RecordDrawTime(float drawMilliseconds, float presentWaitMilliseconds);

    bool mIsDebug = true;


private:
    Debugger();
    ~Debugger();

    // 初期化しているかどうかのフラグ
    bool mIsInitialized;
    HWND mHostWindow = nullptr;
    // ImGuiを表示しているか。F1で切り替える。隠している間はImGuiのフレームを回さない
    bool mIsVisible = true;
    // Play中にシーンカメラを映すか。F3で切り替え、Playを抜けると戻す。ゲームを動かしたままトップビューなどで様子を見るために使う
    bool mIsSceneCameraInPlay = false;
    // BeginFrameでImGuiのフレームを開始したか。EndFrameでRenderを呼んでよいかの判定に使う
    bool mIsFrameStarted = false;

    GameObject* mSelectedObject = nullptr; // 選択中のオブジェクト
    GameObject* mFocusRequestObject = nullptr; // このフレームにシーンカメラを寄せる対象。処理後はすぐ空に戻す
    // このフレームに描いたGizmoの上にマウスがあるか。Gizmoを掴むクリックで、奥のオブジェクトを選ばないために使う
    bool mIsMouseOverGizmo = false;

    /**
     * @brief このフレームでImGuiのフレームを回すかを返す
     * @return 初期化済みで、デバッグ表示が有効で、F1で隠していない場合はtrue
     */
    bool IsFrameActive() const { return mIsInitialized && mIsDebug && mIsVisible; }

    /**
     * @brief 対象とその子孫の見た目が画面に収まる位置へ、シーンカメラを移動する
     * @param target 映すオブジェクト
     * @param viewCamera 移動するカメラ。SceneCameraControllerを持たない場合は何もしない
     */
    void FocusSceneCamera(GameObject* target, CameraComponent* viewCamera);
    /**
     * @brief GameViewを左クリックした位置に映っているオブジェクトを選択する
     *
     * ImGuiのウィンドウやGizmoの上のクリックは、それらの操作として扱い選択を変えない。
     * 何も映っていない所をクリックした場合は選択を外す。
     * @param objects 選択の候補にするシーンのオブジェクト一覧
     * @param viewCamera 画面を映しているカメラ
     */
    void SelectObjectAtCursor(const std::vector<GameObject*>& objects, CameraComponent* viewCamera);
    void ShowHierarchy(const std::vector<GameObject*>& objects);
    void ShowInspector(CameraComponent* viewCamera);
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
    // 画面の切り替え（Present）で、垂直同期やGPUの描画を待った時間。処理に余裕があるほど長くなるため、描画の時間とは分けて持つ。
    float mLatestPresentWaitTimeMs = 0.0f;
    bool mHasFrameTimestamp = false;
    std::chrono::steady_clock::time_point mLastFrameTimestamp;
};

