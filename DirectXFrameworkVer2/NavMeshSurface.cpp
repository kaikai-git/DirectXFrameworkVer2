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

/**
 * @brief StaticMeshデータをRecastに対応するデータ構造に変換し
 * デバッグ描画データを作成
 *
 * @return 
 */
bool NavMeshSurface::Build()
{
    MeshRenderer* meshRenderer = mOwner->GetComponent<MeshRenderer>();
    if (!meshRenderer)
    {
        std::cerr << "NavMeshSurface: MeshRenderer not found." << std::endl;

        return false;
    }

    Transform* transform = mOwner->GetComponent<Transform>();
    if (!transform)
    {
        std::cerr << "NavMeshSurface: Transform not found." << std::endl;

        return false;
    }

    std::shared_ptr<const StaticMesh> staticMesh = meshRenderer->GetStaticMesh();

    if (!staticMesh)
    {
        std::cerr << "NavMeshSurface: StaticMesh is null." << std::endl;

        return false;
    }

    NavigationBuildSource source{};
    source.mesh = staticMesh;
    source.worldMatrix = transform->GetWolrdMatrix();

    //出力配列
    std::vector<float> vertices;
    std::vector<int> indices;

    //staticMeshをRecast入力形式へ変換
    const bool result =  NavigationSystem::GetInstance().CollectGeometry({ source }, vertices, indices);
    if (!result)
    {
        std::cerr << "CollectGeometory failed" << std::endl;

        return false;
    }

    //Recast／DetourのNavMeshを生成する
    const bool recastResult = NavigationSystem::GetInstance().Build(vertices,indices,mBuildSettings);
    if (!recastResult)
    {
        std::cerr << "Recast heightfield build failed."  << std::endl;

        return false;
    }


    std::cout  << "CollectGeometry result: "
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

    //Recastへ渡した元の三角形を、線として描画するためのデータを作る　今は表示しなくても良いかも
    if (!CreateInputGeometryDebugMesh(vertices,indices))
    {
        std::cerr << "Failed to create input geometry debug mesh." << std::endl;

        return false;
    }

    //完成したNavMeshのデバッグ表示を作る
    if (!CreateNavMeshDebugMesh())
    {
        std::cerr << "Failed to create NavMesh debug mesh." << std::endl;
        return false;
    }

    return result;
}

void NavMeshSurface::Draw(Renderer* renderer)
{
    // デバッグ頂点はすでにワールド座標なので、
    // 描画時のワールド行列には単位行列を使う
    DirectX::SimpleMath::Matrix identity =  DirectX::SimpleMath::Matrix::Identity;

    ID3D11DeviceContext* deviceContext = Renderer::GetDeviceContext();

    renderer->SetWorldMatrix(&identity);

    //入力モデルの三角形
    if (mDrawInputGeometry && mHasDebugMesh && !mDebugLineIndices.empty())
    {
        deviceContext->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_LINELIST);
        mDebugShader.SetGPU();
        mDebugVertexBuffer.SetGPU();
        mDebugIndexBuffer.SetGPU();

        // 入力形状を描画
        deviceContext->DrawIndexed(static_cast<UINT>( mDebugLineIndices.size()), 0, 0);
    }

    //NavMeshの輪郭の三角形描画
    if (mDrawNavMesh && mHasNavMeshDebugMesh&& !mNavMeshDebugLineIndices.empty())
    {
        //// NavMeshを描画
        deviceContext->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_LINELIST);

        mDebugShader.SetGPU();

        // NavMesh専用バッファへ切り替える
        mNavMeshDebugVertexBuffer.SetGPU();
        mNavMeshDebugIndexBuffer.SetGPU();

        deviceContext->DrawIndexed(static_cast<UINT>(mNavMeshDebugLineIndices.size()), 0, 0);
    }

    //塗りつぶしのNavMeshの描画
    if (mDrawNavMesh && !mNavMeshDebugTriangleIndices.empty())
    {
        deviceContext->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

        mDebugShader.SetGPU();
        mNavMeshDebugVertexBuffer.SetGPU();
        mNavMeshDebugTriangleIndexBuffer.SetGPU();

        deviceContext->DrawIndexed(static_cast<UINT>(mNavMeshDebugTriangleIndices.size()), 0, 0);
    }
}


/**
 * @brief NavMeshのデバッグ表示
 * 
 *
 * @return 
 */
bool NavMeshSurface::CreateNavMeshDebugMesh()
{
    std::vector<float> vertices;
    std::vector<unsigned int> lineIndices;
    std::vector<unsigned int> triangleIndices;

    if (!NavigationSystem::GetInstance().CollectNavMeshDebugGeometry
    (
        vertices,
        lineIndices,
        triangleIndices)
    )
    {
        mHasNavMeshDebugMesh = false;
        return false;
    }

    mNavMeshDebugVertices.clear();
    mNavMeshDebugLineIndices = std::move(lineIndices);
    mNavMeshDebugTriangleIndices = std::move(triangleIndices);

    mNavMeshDebugTriangleIndexBuffer.Create(mNavMeshDebugTriangleIndices);

    const size_t vertexCount = vertices.size() / 3;
    mNavMeshDebugVertices.reserve(vertexCount);

    for (size_t i = 0; i < vertexCount; ++i)
    {
        VERTEX_3D vertex{};

        vertex.position = DirectX::SimpleMath::Vector3(
            vertices[i * 3 + 0],
            vertices[i * 3 + 1],
            vertices[i * 3 + 2]
        );

        //NavMeshは水色で表示
        vertex.color = DirectX::SimpleMath::Color(0.0f, 1.0f, 1.0f, 0.4f);

        mNavMeshDebugVertices.push_back(vertex);
    }

    mNavMeshDebugVertexBuffer.Create(mNavMeshDebugVertices);
    mNavMeshDebugIndexBuffer.Create(mNavMeshDebugLineIndices);

    mHasNavMeshDebugMesh = true;

    return true;
}

bool NavMeshSurface::CreateInputGeometryDebugMesh(
    const std::vector<float>& vertices,
    const std::vector<int>& indices)
{
    mHasDebugMesh = false;
    mDebugVertices.clear();
    mDebugLineIndices.clear();

    if (vertices.empty() ||
        indices.empty() ||
        vertices.size() % 3 != 0 ||
        indices.size() % 3 != 0)
    {
        return false;
    }

    const size_t vertexCount = vertices.size() / 3;
    mDebugVertices.reserve(vertexCount);

    for (size_t i = 0; i < vertexCount; ++i)
    {
        VERTEX_3D vertex{};

        vertex.position =
            DirectX::SimpleMath::Vector3(
                vertices[i * 3 + 0],
                vertices[i * 3 + 1],
                vertices[i * 3 + 2]);

        // 緑色で描画する
        vertex.color =
            DirectX::SimpleMath::Color(
                0.0f,
                1.0f,
                0.0f,
                1.0f);

        mDebugVertices.push_back(vertex);
    }

    const size_t triangleCount = indices.size() / 3;

    // 1三角形につき3本の線、
    // 1本につき2インデックス必要
    mDebugLineIndices.reserve(triangleCount * 6);

    for (size_t triangle = 0;
        triangle < triangleCount;
        ++triangle)
    {
        const int i0 = indices[triangle * 3 + 0];
        const int i1 = indices[triangle * 3 + 1];
        const int i2 = indices[triangle * 3 + 2];

        if (i0 < 0 || i1 < 0 || i2 < 0)
        {
            return false;
        }

        if (static_cast<size_t>(i0) >= vertexCount ||
            static_cast<size_t>(i1) >= vertexCount ||
            static_cast<size_t>(i2) >= vertexCount)
        {
            return false;
        }

        // 辺0：頂点0から頂点1
        mDebugLineIndices.push_back(
            static_cast<unsigned int>(i0));
        mDebugLineIndices.push_back(
            static_cast<unsigned int>(i1));

        // 辺1：頂点1から頂点2
        mDebugLineIndices.push_back(
            static_cast<unsigned int>(i1));
        mDebugLineIndices.push_back(
            static_cast<unsigned int>(i2));

        // 辺2：頂点2から頂点0
        mDebugLineIndices.push_back(
            static_cast<unsigned int>(i2));
        mDebugLineIndices.push_back(
            static_cast<unsigned int>(i0));
    }

    if (mDebugVertices.empty() ||
        mDebugLineIndices.empty())
    {
        return false;
    }

    // 作成した頂点と線インデックスをGPUへ転送する
    mDebugVertexBuffer.Create(mDebugVertices);
    mDebugIndexBuffer.Create(mDebugLineIndices);

    // テクスチャを使用せず、頂点カラーだけを出力するデバッグ線用シェーダー
    mDebugShader.Create(
        "Shader/VertexShader.hlsl",
        "Shader/DebugLinePixelShader.hlsl",
        InputElementType::MODEL);

    mHasDebugMesh = true;
    return true;
}

void NavMeshSurface::LoadComponent(const nlohmann::json& compJson)
{
    mDrawInputGeometry = compJson.value("DrawInputGeometry", mDrawInputGeometry);
    mDrawNavMesh = compJson.value("DrawNavMesh",mDrawNavMesh);

    // Recast設定値を読み込む。キーがない場合は現在の初期値を維持する。
    mBuildSettings.cellSize =
        compJson.value("CellSize", mBuildSettings.cellSize);
    mBuildSettings.cellHeight =
        compJson.value("CellHeight", mBuildSettings.cellHeight);
    mBuildSettings.agentHeight =
        compJson.value("AgentHeight", mBuildSettings.agentHeight);
    mBuildSettings.agentRadius =
        compJson.value("AgentRadius", mBuildSettings.agentRadius);
    mBuildSettings.agentMaxClimb =
        compJson.value("AgentMaxClimb", mBuildSettings.agentMaxClimb);
    mBuildSettings.agentMaxSlope =
        compJson.value("AgentMaxSlope", mBuildSettings.agentMaxSlope);
    mBuildSettings.regionMinSize =
        compJson.value("RegionMinSize", mBuildSettings.regionMinSize);
    mBuildSettings.regionMergeSize =
        compJson.value("RegionMergeSize", mBuildSettings.regionMergeSize);
    mBuildSettings.edgeMaxLength =
        compJson.value("EdgeMaxLength", mBuildSettings.edgeMaxLength);
    mBuildSettings.edgeMaxError =
        compJson.value("EdgeMaxError", mBuildSettings.edgeMaxError);
    mBuildSettings.verticesPerPolygon =
        compJson.value("VerticesPerPolygon", mBuildSettings.verticesPerPolygon);
    mBuildSettings.detailSampleDistance =
        compJson.value("DetailSampleDistance", mBuildSettings.detailSampleDistance);
    mBuildSettings.detailSampleMaxError =
        compJson.value("DetailSampleMaxError", mBuildSettings.detailSampleMaxError);
}

nlohmann::json NavMeshSurface::SaveComponent()
{
    nlohmann::json compJson;
	compJson["Type"] = componentName;	//読み込み時にどのコンポーネントか判別するため
    compJson["DrawInputGeometry"] = mDrawInputGeometry;
    compJson["DrawNavMesh"] = mDrawNavMesh;

    compJson["CellSize"] = mBuildSettings.cellSize;
    compJson["CellHeight"] = mBuildSettings.cellHeight;
    compJson["AgentHeight"] = mBuildSettings.agentHeight;
    compJson["AgentRadius"] = mBuildSettings.agentRadius;
    compJson["AgentMaxClimb"] = mBuildSettings.agentMaxClimb;
    compJson["AgentMaxSlope"] = mBuildSettings.agentMaxSlope;
    compJson["RegionMinSize"] = mBuildSettings.regionMinSize;
    compJson["RegionMergeSize"] = mBuildSettings.regionMergeSize;
    compJson["EdgeMaxLength"] = mBuildSettings.edgeMaxLength;
    compJson["EdgeMaxError"] = mBuildSettings.edgeMaxError;
    compJson["VerticesPerPolygon"] = mBuildSettings.verticesPerPolygon;
    compJson["DetailSampleDistance"] = mBuildSettings.detailSampleDistance;
    compJson["DetailSampleMaxError"] = mBuildSettings.detailSampleMaxError;

    return compJson;
}

void NavMeshSurface::DebugComponent()
{
    ImGui::Checkbox(
        "Draw Input Geometry",
        &mDrawInputGeometry);

    ImGui::Checkbox("Draw NavMesh",&mDrawNavMesh);

    if (ImGui::Button("Build NavMesh"))
    {
        Build();
    }

    ImGui::SeparatorText("Agent Settings");

    ImGui::DragFloat(
        "AgentHeight",
        &mBuildSettings.agentHeight,
        0.1f,
        0.1f,
        10.0f);

    ImGui::DragFloat(
        "AgentRadius",
        &mBuildSettings.agentRadius,
        0.05f,
        0.0f,
        5.0f);

    ImGui::DragFloat(
        "AgentMaxClimb",
        &mBuildSettings.agentMaxClimb,
        0.05f,
        0.0f,
        5.0f);

    ImGui::DragFloat(
        "Agent Max Slope",
        &mBuildSettings.agentMaxSlope,
        1.0f,
        0.0f,
        89.0f);

    ImGui::SeparatorText("Voxel Settings");

    ImGui::DragFloat(
        "Cell Size",
        &mBuildSettings.cellSize,
        0.01f,
        0.01f,
        2.0f);

    ImGui::DragFloat(
        "Cell Height",
        &mBuildSettings.cellHeight,
        0.01f,
        0.01f,
        2.0f);
}
