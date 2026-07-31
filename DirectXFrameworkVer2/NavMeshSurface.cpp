#include "NavMeshSurface.h"
#include "Transform.h"
#include "MeshRenderer.h"
#include "GameObject.h"
#include "NavigationSystem.h"

/**
 * @brief NavMeshSurfaceを初期化する
 * @param owner NavMesh生成元となるGameObject
 * @param updateOrder ステージ描画後にNavMeshを重ねるための描画順
 */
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
    // NavMesh生成元のモデルを保持しているMeshRendererを取得する。
    MeshRenderer* meshRenderer = mOwner->GetComponent<MeshRenderer>();
    if (!meshRenderer)
    {
        std::cerr << "NavMeshSurface: MeshRenderer not found." << std::endl;

        return false;
    }

    // ローカル頂点をワールド座標へ変換するためのTransformを取得する。
    Transform* transform = mOwner->GetComponent<Transform>();
    if (!transform)
    {
        std::cerr << "NavMeshSurface: Transform not found." << std::endl;

        return false;
    }

    // 頂点・インデックス・サブセットを持つStaticMeshを取得する。
    std::shared_ptr<const StaticMesh> staticMesh = meshRenderer->GetStaticMesh();

    if (!staticMesh)
    {
        std::cerr << "NavMeshSurface: StaticMesh is null." << std::endl;

        return false;
    }

    // 生成元メッシュとワールド上の配置情報を1つにまとめる。
    NavigationBuildSource source{};
    source.mesh = staticMesh;
    source.worldMatrix = transform->GetWolrdMatrix();

    // Recastへ渡す出力配列。
    std::vector<float> vertices; ///< 頂点座標をx, y, zの順で格納する
    std::vector<int> indices;    ///< 3要素で1個の三角形を表す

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

    {
        std::vector<dtPolyRef> polygonPath;
        DirectX::SimpleMath::Vector3 nearestStart;
        DirectX::SimpleMath::Vector3 nearestEnd;


        std::vector<DirectX::SimpleMath::Vector3> pathPoints;

        const bool found =
            NavigationSystem::GetInstance().FindPath(DirectX::SimpleMath::Vector3(55.0f, 1.0f, 0.0f),
                DirectX::SimpleMath::Vector3(105.0f, 1.0f, 5.0f),pathPoints);

        std::cout  << "Straight path found: " << std::boolalpha << found << std::endl;

        std::cout << "Path point count: " << pathPoints.size() << std::endl;

        //見つかったらパス描画
        if (found)
        {
            if (!CreatePathDebugMesh(pathPoints))
            {
                std::cerr << "Failed to create path debug mesh."  << std::endl;
            }
        }

        for (const auto& point : pathPoints)
        {
            std::cout << point.x << ", "  << point.y << ", "  << point.z  << std::endl;
        }

    }
    // ここへ到達した時点で、変換・NavMesh生成・デバッグデータ生成はすべて成功
    return result;
}

/**
 * @brief Recast入力形状と完成したNavMeshをデバッグ描画する
 * @param renderer ワールド行列を設定するレンダラー
 */
void NavMeshSurface::Draw(Renderer* renderer)
{
    // デバッグ頂点はすでにワールド座標なので、
    // 描画時のワールド行列には単位行列を使う
    DirectX::SimpleMath::Matrix identity =  DirectX::SimpleMath::Matrix::Identity;

    ID3D11DeviceContext* deviceContext = Renderer::GetDeviceContext();

    renderer->SetWorldMatrix(&identity);

    // Recastへ渡した入力モデルの三角形を線分として描画する。
    if (mDrawInputGeometry && mHasDebugMesh && !mDebugLineIndices.empty())
    {
        deviceContext->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_LINELIST);
        mDebugShader.SetGPU();
        mDebugVertexBuffer.SetGPU();
        mDebugIndexBuffer.SetGPU();

        // 入力形状を描画
        deviceContext->DrawIndexed(static_cast<UINT>( mDebugLineIndices.size()), 0, 0);
    }

    // 完成したNavMeshポリゴンの輪郭を線分として描画する。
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

    // DetailMeshから取得した三角形でNavMeshの歩行可能面を塗りつぶす。
    if (mDrawNavMesh && !mNavMeshDebugTriangleIndices.empty())
    {
        deviceContext->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

        mDebugShader.SetGPU();
        mNavMeshDebugVertexBuffer.SetGPU();
        mNavMeshDebugTriangleIndexBuffer.SetGPU();

        deviceContext->DrawIndexed(static_cast<UINT>(mNavMeshDebugTriangleIndices.size()), 0, 0);
    }

    //経路線を描画
    if (mDrawPath && mHasPathDebugMesh && !mPathDebugLineIndices.empty())
    {
        deviceContext->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_LINELIST);

        mDebugShader.SetGPU();
        mPathDebugVertexBuffer.SetGPU();
        mPathDebugIndexBuffer.SetGPU();

        deviceContext->DrawIndexed(static_cast<UINT>(mPathDebugLineIndices.size()),0,0);
    }
}


/**
 * @brief Detour NavMeshからデバッグ描画用GPUバッファを生成する
 * 
 *
 * @return 頂点・輪郭線・塗りつぶし面を生成できた場合true
 */
bool NavMeshSurface::CreateNavMeshDebugMesh()
{
    std::vector<float> vertices;               ///< Detourから取得した頂点座標
    std::vector<unsigned int> lineIndices;     ///< NavMeshの輪郭線用インデックス
    std::vector<unsigned int> triangleIndices; ///< NavMeshの塗りつぶし面用インデックス

    // Detour固有のタイル・ポリゴン・DetailMeshを単純な描画用配列へ変換する。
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

    // 取得結果をコンポーネントのCPU側データへ保存する。
    mNavMeshDebugVertices.clear();
    mNavMeshDebugLineIndices = std::move(lineIndices);
    mNavMeshDebugTriangleIndices = std::move(triangleIndices);

    // 塗りつぶし用インデックスをGPUへ転送する。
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
        vertex.color = navMeshColor;

        mNavMeshDebugVertices.push_back(vertex);
    }

    // 頂点と輪郭線用インデックスをGPUへ転送する。
    mNavMeshDebugVertexBuffer.Create(mNavMeshDebugVertices);
    mNavMeshDebugIndexBuffer.Create(mNavMeshDebugLineIndices);

    mHasNavMeshDebugMesh = true;

    return true;
}

/**
 * @brief Recast入力形状から三角形の辺を描くGPUバッファを生成する
 * @param vertices 頂点座標をx, y, zの順で格納した配列
 * @param indices 3要素で1個の三角形を表すインデックス配列
 * @return 入力形状のデバッグ描画データを生成できた場合true
 */
bool NavMeshSurface::CreateInputGeometryDebugMesh(
    const std::vector<float>& vertices,
    const std::vector<int>& indices)
{
    // 再ビルド前に以前の入力形状データを破棄する。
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

    const size_t vertexCount = vertices.size() / 3; ///< float 3要素を1頂点として数える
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

    const size_t triangleCount = indices.size() / 3; ///< インデックス3要素を1三角形として数える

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

bool NavMeshSurface::CreatePathDebugMesh(const std::vector<DirectX::SimpleMath::Vector3>& pathPoints)
{
    mHasPathDebugMesh = false;

    mPathDebugVertices.clear();
    mPathDebugLineIndices.clear();

    // 線を描くには最低2点必要
    if (pathPoints.size() < 2)
    {
        return false;
    }

    mPathDebugVertices.reserve(pathPoints.size());

    //経路座標を描画用頂点へ変換
    for (const auto& point : pathPoints)
    {
        VERTEX_3D vertex{};
        vertex.position = point;

        // NavMesh面との重なりを避けるため少し上げる
        vertex.position.y += 0.08f;

        // 経路は赤色で表示
        vertex.color = DirectX::SimpleMath::Color(
            1.0f,
            0.0f,
            0.0f,
            1.0f);

        mPathDebugVertices.push_back(vertex);
    }

    //隣り合う通過地点を線で結ぶ
    for (size_t i = 0; i + 1 < pathPoints.size(); ++i)
    {
        mPathDebugLineIndices.push_back(static_cast<unsigned int>(i));

        mPathDebugLineIndices.push_back(static_cast<unsigned int>(i + 1));
    }

    //GPUバッファを生成する
    mPathDebugVertexBuffer.Create(mPathDebugVertices);
    mPathDebugIndexBuffer.Create(mPathDebugLineIndices);

    mHasPathDebugMesh = true;

    return true;
}

/**
 * @brief JSONからNavMesh生成設定とデバッグ表示設定を読み込む
 */
void NavMeshSurface::LoadComponent(const nlohmann::json& compJson)
{
    // 入力形状と完成NavMeshの表示状態を復元する。
    mDrawInputGeometry = compJson.value("DrawInputGeometry", mDrawInputGeometry);
    mDrawNavMesh = compJson.value("DrawNavMesh",mDrawNavMesh);
    mDrawPath =compJson.value("DrawPath",mDrawPath);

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

/**
 * @brief NavMesh生成設定とデバッグ表示設定をJSONへ保存する
 */
nlohmann::json NavMeshSurface::SaveComponent()
{
    nlohmann::json compJson;
	compJson["Type"] = componentName;	//読み込み時にどのコンポーネントか判別するため
    compJson["DrawInputGeometry"] = mDrawInputGeometry;
    compJson["DrawNavMesh"] = mDrawNavMesh;
    compJson["DrawPath"] = mDrawPath;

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

/**
 * @brief InspectorへNavMeshの表示切替・ビルド操作・生成設定を表示する
 */
void NavMeshSurface::DebugComponent()
{
    // 入力形状の表示
    ImGui::Checkbox("Draw Input Geometry", &mDrawInputGeometry);

    //完成NavMeshの表示
    ImGui::Checkbox("Draw NavMesh",&mDrawNavMesh);

    //経路の描画
    ImGui::Checkbox("Draw Path", &mDrawPath);

    // 現在のInspector設定でNavMeshを再生成する。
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
