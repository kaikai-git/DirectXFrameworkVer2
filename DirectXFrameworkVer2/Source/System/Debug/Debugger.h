#pragma once
#include <Windows.h>
#include <d3d11.h>
#include <wrl/client.h>
#include <DirectXMath.h>
#include "imgui.h"
#include "imgui_impl_win32.h"
#include "imgui_impl_dx11.h"
#include <vector>
#include "Transform.h"

using Microsoft::WRL::ComPtr;

class GameObject;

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

    // 描画開始前の処理
    void BeginFrame();

    // 描画終了後の処理
    void EndFrame();

    void ShowSceneObjList(const	std::vector<GameObject*>m_Objects);
    void ShowCurrentSceneName();
    void GenerateGameObject();

    void AddComponentOnGUI(GameObject* gameObject );

    void DebugDrawRay();
    void DrawTransformGizmo(Transform& transform, const DirectX::XMMATRIX& viewMatrix, const DirectX::XMMATRIX& projMatrix);
    bool isDebug = true;


private:
    Debugger();
    ~Debugger();

    // 初期化しているかどうかのフラグ
    bool isInitialized;

    GameObject* selectedObject = nullptr; // 選択中のオブジェクト
    void ShowHierarchy(const std::vector<GameObject*>& objects);
    void ShowInspector();
    void DrawObjectTree(GameObject* obj); // 再帰関数
};

