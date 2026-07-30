#include "NavMeshSurface.h"
#include "Transform.h"
#include "MeshRenderer.h"
#include "GameObject.h"
#include "NavigationSystem.h"

NavMeshSurface::NavMeshSurface(GameObject* owner,const int& updateOrder)
    : Component(owner, updateOrder)
{
    componentName = "NavMeshSurface";
}

bool NavMeshSurface::Build()
{
    MeshRenderer* meshRenderer = mOwner->GetComponent<MeshRenderer>();
    if (!meshRenderer)
    {
        std::cerr
            << "NavMeshSurface: MeshRenderer not found."
            << std::endl;

        return false;
    }

    Transform* transform = mOwner->GetComponent<Transform>();
    if (!transform)
    {
        std::cerr
            << "NavMeshSurface: Transform not found."
            << std::endl;

        return false;
    }

    std::shared_ptr<const StaticMesh> staticMesh = meshRenderer->GetStaticMesh();

    if (!staticMesh)
    {
        std::cerr
            << "NavMeshSurface: StaticMesh is null."
            << std::endl;

        return false;
    }

    NavigationBuildSource source{};
    source.mesh = staticMesh;
    source.worldMatrix = transform->GetWolrdMatrix();


    std::vector<float> vertices;
    std::vector<int> indices;


    const bool result = 
        NavigationSystem::GetInstance().CollectGeometry({ source }, vertices, indices);

    std::cout
        << "CollectGeometry result: "
        << std::boolalpha
        << result
        << std::endl;

    std::cout
        << "Vertex count: "
        << vertices.size() / 3
        << std::endl;

    std::cout
        << "Triangle count: "
        << indices.size() / 3
        << std::endl;

    return result;
}

void NavMeshSurface::LoadComponent(const nlohmann::json& compJson)
{
}

nlohmann::json NavMeshSurface::SaveComponent()
{
    nlohmann::json compJson;
    compJson["Type"] = componentName;	//読み込み時にどのコンポーネントか判別するため

    return compJson;
}

void NavMeshSurface::DebugComponent()
{
    if (ImGui::Button("Build NavMesh"))
    {
        Build();
    }
}
