#include "NavMeshSurface.h"
#include "Transform.h"
#include "MeshRenderer.h"
#include "GameObject.h"
#include "NavigationSystem.h"
#include "NavigationBuildSource.h"
#include "Environment/DoorBehaviour.h"

namespace
{
    /**
     * @brief ドアの板や、ドアに付いた打ち付けの板など、ドアと一緒に動くGameObjectかを判定する
     * @param gameObject 調べるGameObject
     * @return 自身か親のどれかがDoorBehaviourを持つ場合true
     */
    bool IsDoorPart(const GameObject* gameObject)
    {
        for (const GameObject* current = gameObject; current; current = current->GetParent())
        {
            if (current->GetComponent<DoorBehaviour>())
            {
                return true;
            }
        }
        return false;
    }
}

/**
 * @brief NavMeshSurfaceを初期化する
 * @param owner NavMesh生成元となるGameObject
 * @param updateOrder ステージ描画後にNavMeshを重ねるための描画順
 */
NavMeshSurface::NavMeshSurface(GameObject* owner,int updateOrder)
    : Component(owner, updateOrder)
{
	// 設定値の表示と永続化を同じ定義にまとめ、親クラスのPropertyにも追加する。
	RegisterBoolProperty("DrawInputGeometry", "Draw Input Geometry", mDrawInputGeometry);
	RegisterBoolProperty("DrawNavMesh", "Draw NavMesh", mDrawNavMesh);
	RegisterStringProperty("NavMeshFilePath", "NavMeshFilePath", mNavMeshFilePath, PropertyFlags::Serialize);
	RegisterFloatProperty("CellSize", "CellSize", mBuildSettings.cellSize, .01f, .01f, 2.0f);
	RegisterFloatProperty("CellHeight", "CellHeight", mBuildSettings.cellHeight, .01f, .01f, 2.0f);
	RegisterFloatProperty("AgentHeight", "AgentHeight", mBuildSettings.agentHeight, .1f, 0.0f, 10.0f);
	RegisterFloatProperty("AgentRadius", "AgentRadius", mBuildSettings.agentRadius, .05f, 0.0f, 5.0f);
	RegisterFloatProperty("AgentMaxClimb", "AgentMaxClimb", mBuildSettings.agentMaxClimb, .05f, 0.0f, 5.0f);
	RegisterFloatProperty("AgentMaxSlope", "AgentMaxSlope", mBuildSettings.agentMaxSlope, 1.0f, 0.0f, 89.0f);
	RegisterFloatProperty("RegionMinSize", "RegionMinSize", mBuildSettings.regionMinSize, 0.1f, 0.0f, 0.0f, PropertyFlags::Serialize);
	RegisterFloatProperty("RegionMergeSize", "RegionMergeSize", mBuildSettings.regionMergeSize, 0.1f, 0.0f, 0.0f, PropertyFlags::Serialize);
	RegisterFloatProperty("EdgeMaxLength", "EdgeMaxLength", mBuildSettings.edgeMaxLength, 0.1f, 0.0f, 0.0f, PropertyFlags::Serialize);
	RegisterFloatProperty("EdgeMaxError", "EdgeMaxError", mBuildSettings.edgeMaxError, 0.1f, 0.0f, 0.0f, PropertyFlags::Serialize);
	RegisterFloatProperty("DetailSampleDistance", "DetailSampleDistance", mBuildSettings.detailSampleDistance, 0.1f, 0.0f, 0.0f, PropertyFlags::Serialize);
	RegisterFloatProperty("DetailSampleMaxError", "DetailSampleMaxError", mBuildSettings.detailSampleMaxError, 0.1f, 0.0f, 0.0f, PropertyFlags::Serialize);
	RegisterIntProperty("VerticesPerPolygon", "VerticesPerPolygon", mBuildSettings.verticesPerPolygon, 1.0f, 0, 0, PropertyFlags::Serialize);

  
}

void NavMeshSurface::StartRuntime()
{
	InitDebugVisuals();
}

/**
 * @brief Edit中の初回描画前に保存済みNavMeshのデバッグ表示を準備する
 */
void NavMeshSurface::StartEditor()
{
	InitDebugVisuals();
}

/**
 * @brief RuntimeのStartを呼ばずにNavMesh表示用データを一度だけ準備する
 */
void NavMeshSurface::InitDebugVisuals()
{
	if (mDebugInitialized) return;
	mDebugInitialized = true;
    //セーブしているNavMeshデータがある場合はそれを呼び出す
    const bool result = NavigationSystem::GetInstance().LoadNavMesh(mNavMeshFilePath);

    // 敵の経路探索に必要なNavMeshの読み込みは上で済んでいる。
    // Releaseビルドでは表示しないため、NavMeshの形を線にしたGPUバッファとデバッグ線用シェーダーは作らない。
    if constexpr (!DebugDrawSettings::IsAvailable)
    {
        return;
    }

    CreateNavMeshDebugMesh();


    // テクスチャを使用せず、頂点カラーだけを出力するデバッグ線用シェーダー
    if (FAILED(mDebugShader.Create("Shader/VertexShader.hlsl","Shader/DebugLinePixelShader.hlsl",InputElementType::Model)))
    {
        return;
    }
}

/**
 * @brief StaticMeshデータをRecastに対応するデータ構造に変換し
 * デバッグ描画データを作成
 *
 * @return 
 */
bool NavMeshSurface::Build()
{
    //シーン内のナビメッシュ元を集める
    std::vector<NavigationBuildSource> source{};
   
    const bool correctResult = CollectBuildSource(source);
    if (!correctResult)
    {
        std::cerr << "CollectGeometory failed" << std::endl;
        return false;
    }

    // Recastへ渡す出力配列。
    std::vector<float> vertices; // 頂点座標をx, y, zの順で格納する
    std::vector<int> indices;    // 3要素で1個の三角形を表す

    //staticMeshをRecast入力形式へ変換
    const bool result = 
        NavigationSystem::GetInstance().CollectGeometry(source, vertices, indices);
    if (!result)
    {
        std::cerr << "CollectGeometory failed" << std::endl;

        return false;
    }

    //Recast／DetourのNavMeshを生成する
    std::vector<DirectX::BoundingOrientedBox> doorways;
    CollectDoorways(doorways);
    const bool recastResult = NavigationSystem::GetInstance().Build(vertices,indices,mBuildSettings, doorways);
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

    // Releaseビルドでは表示しないため、デバッグ表示用のデータは作らずにNavMeshの保存へ進む。
    if constexpr (DebugDrawSettings::IsAvailable)
    {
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
    }
    // ここへ到達した時点で、変換・NavMesh生成・（Debugビルドでは）デバッグデータ生成はすべて成功

    //NavMeshを保存
    const bool resultSave = NavigationSystem::GetInstance().SaveNavMesh(mNavMeshFilePath);
    std::cout << "Save NavMesh: " << std::boolalpha << resultSave << std::endl;

    return result;
}

/**
 * @brief Recast入力形状と完成したNavMeshをデバッグ描画する
 * @param renderer ワールド行列を設定するレンダラー
 */
void NavMeshSurface::DrawDebug(Renderer* renderer)
{
    if (!mDebugShader.IsValid()) return;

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
        Renderer::SetBlendState(BlendState::AlphaBlend);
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

   
}

/**
 * @brief シーン内のNavMeshを反映するデータを集める
 * @param outSources Recast入力へ使用するメッシュとワールド行列の配列
 * @return 1件以上の有効な生成元を収集できた場合true
 */
bool NavMeshSurface::CollectBuildSource(std::vector<NavigationBuildSource>& outSources) const
{
    outSources.clear();
    Scene* curentScene = SceneManager::GetInstance().GetCurrentScene();

    const std::vector<GameObject*> gameObjects = curentScene->GetRawCurrentSceneGameObjects();

    for (GameObject* gameObject : gameObjects)
    {
        if(!gameObject->IsActive())
        {
            continue;
        }

        MeshRenderer* meshRenderer = gameObject->GetComponent<MeshRenderer>();
        Transform* transform = gameObject->GetComponent<Transform>();

        // GameObjectが有効でもMeshRenderer自体が無効なら描画対象ではないため、ベイク形状にも含めない。
        if (!meshRenderer || !meshRenderer->IsEnabled() || !transform)
        {
            continue;
        }

        // ドアは開け閉めで動き、閉じた板を焼き込むと戸口が通れなくなるため含めない。
        // 閉じているかどうかは実行中に敵が確かめて開け、板で塞がれた場合は戸口の通行止めで迂回させる。
        if (IsDoorPart(gameObject))
        {
            continue;
        }

        std::shared_ptr<const StaticMesh> staticMesh = meshRenderer->GetStaticMesh();

        NavigationBuildSource source{};
        source.mesh = staticMesh;
        source.worldMatrix = transform->GetMutableWorldMatrix();
        outSources.push_back(source);
    }

    return !outSources.empty();

}

void NavMeshSurface::CollectDoorways(std::vector<DirectX::BoundingOrientedBox>& outDoorways) const
{
    outDoorways.clear();
    Scene* currentScene = SceneManager::GetInstance().GetCurrentScene();
    if (!currentScene)
    {
        return;
    }

    for (GameObject* gameObject : currentScene->GetRawCurrentSceneGameObjects())
    {
        if (!gameObject->IsActive())
        {
            continue;
        }
        const DoorBehaviour* door = gameObject->GetComponent<DoorBehaviour>();
        DirectX::BoundingOrientedBox closedBox;
        if (door && door->TryGetClosedWorldBox(closedBox))
        {
            outDoorways.push_back(closedBox);
        }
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
        Vertex3D vertex{};

        vertex.position = DirectX::SimpleMath::Vector3(
            vertices[i * 3 + 0],
            vertices[i * 3 + 1],
            vertices[i * 3 + 2]
        );

        //NavMeshは水色で表示
        vertex.color = mNavMeshColor;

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
        Vertex3D vertex{};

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



    mHasDebugMesh = true;
    return true;
}



/**
 * @brief InspectorへNavMeshの表示切替・ビルド操作・生成設定を表示する
 */
void NavMeshSurface::DebugComponent()
{
	Component::DebugComponent();
	// 設定の編集だけではGPUリソースや経路を破棄せず、明示操作で再生成する。
	if (ImGui::Button("Build NavMesh"))
	{
		Build();
	}
}
