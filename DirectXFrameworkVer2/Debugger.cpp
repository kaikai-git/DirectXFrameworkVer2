#include "Debugger.h"
#include "GameObject.h"
#include "Component.h"
#include "SceneManager.h"
#include <string>
Debugger::Debugger() : isInitialized(false)
{

}

Debugger::~Debugger()
{
    if (isInitialized) {
        ImGui_ImplDX11_Shutdown();
        ImGui_ImplWin32_Shutdown();
        ImGui::DestroyContext();
    }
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

    ImGui::StyleColorsDark();

    // ImGuiのWindows用バックエンドとDirectX11用バックエンドの初期化をする
    ImGui_ImplWin32_Init(hWnd);
    ImGui_ImplDX11_Init(device.Get(), context.Get());



    isInitialized = true;
}


void Debugger::BeginFrame()
{
    if (!isInitialized)
    {
        return;
    }

    ImGui_ImplDX11_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();
    ShowCurrentSceneName();
    DebugDrawRay();

    ShowSceneObjList(SceneManager::GetInstance().GetCurrentScene()->GetRawCurrentSceneGameObjects());
}

void Debugger::EndFrame()
{
    if (!isInitialized)
    {
        return;
    }

    ImGui::Render();
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
}


void Debugger::ShowSceneObjList(const std::vector<GameObject*>m_Objects)
{

    if (!isInitialized)
    {
        return;
    }

    // ImGui ウィンドウ
    ImGui::SetNextWindowSize(ImVec2(300, 200), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowPos(ImVec2(10, 10), ImGuiCond_FirstUseEver);
    ImGui::Begin("Object Lists");


    //各オブジェクトの基礎情報とコンポーネントを表示
    for (size_t i = 0; i < m_Objects.size(); ++i)
    {
        auto& obj = m_Objects[i];
        std::string nodeName = obj->GetName();


        ImGui::PushID((void*)obj);
        if (ImGui::TreeNode(nodeName.c_str()))
        {
            //IsActiveフラグ
            std::string checkboxLabel = "IsActive##" + std::to_string(i);
            bool value = obj->GetActive();
            if (ImGui::Checkbox(checkboxLabel.c_str(), &value))
            {
                obj->SetActive(value);
            }

            //レイヤープルダウン
            std::string layerLabel = "Layer##" + std::to_string(i);

            //コンポーネントのデバッグ
            for (auto& component : obj->components)
            {
                component->DebugComponent();
            }

            ImGui::Separator();
            ImGui::TreePop();
        }
        ImGui::PopID();

    }

    ImGui::End();
}

void Debugger::ShowCurrentSceneName()
{

    if (!isInitialized)
    {
        return;
    }

    // ImGui ウィンドウ
    ImGui::SetNextWindowSize(ImVec2(300, 200), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowPos(ImVec2(20, 10), ImGuiCond_FirstUseEver);
    ImGui::Begin("ChangeSceneWindow");

    static char currentSceneName[20] = "";
    ImGui::InputText("currentSceneName", currentSceneName, sizeof(currentSceneName));
    if (ImGui::Button("Title"))
    {
       // SceneManager::GetInstance().RequestChangeScene(TITLE);
    }
 
    ImGui::End();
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