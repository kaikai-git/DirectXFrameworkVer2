#include "NavMeshSurface.h"
#include "Transform.h"
#include "SceneManager.h"
#include <iostream>
#include "MeshRenderer.h"
#include "GameObject.h"
#include "NavigationSystem.h"
#include "NavigationBuildSource.h"
#include "NavMeshAgent.h"
#include "NavMeshObstacle.h"
#include "DoorBehaviour.h"
#include "DoorBarricade.h"
#include <unordered_set>

namespace
{
    /**
     * @brief 障害物と、その子孫のGameObjectをすべて集める
     *
     * 障害物の見た目が子オブジェクトに分かれていても、まとめて「形を焼かずに遮断範囲で置き換える」対象にするため。
     * 全メッシュについて祖先に障害物がいるかを上へたどるより、障害物から下へたどる方が少ない手間で済む。
     * 子孫は有効かどうかで絞らずにすべてたどる。
     * @param obstacleRoots 有効なNavMeshObstacleを持つGameObject
     * @return 障害物とその子孫
     */
    std::unordered_set<const GameObject*> CollectObstacleHierarchy(const std::vector<GameObject*>& obstacleRoots)
    {
        std::vector<GameObject*> obstacleHierarchy = obstacleRoots;
        std::unordered_set<const GameObject*> obstacleObjects;
        while (!obstacleHierarchy.empty())
        {
            const GameObject* object = obstacleHierarchy.back();
            obstacleHierarchy.pop_back();
            // 階層内に別の障害物があっても、その子孫は一度だけ調べればよい。
            if (!obstacleObjects.insert(object).second)
            {
                continue;
            }
            const std::vector<GameObject*> children = object->GetChildren();
            obstacleHierarchy.insert(obstacleHierarchy.end(), children.begin(), children.end());
        }
        return obstacleObjects;
    }

    /**
     * @brief x, y, zの順に並んだ座標から、単色のデバッグ描画用頂点を作る
     * @param positions 頂点座標をx, y, zの順で格納した配列
     * @param color すべての頂点に設定する色
     * @return デバッグ描画用の頂点
     */
    std::vector<Vertex3D> ToDebugVertices(const std::vector<float>& positions, const DirectX::SimpleMath::Color& color)
    {
        const size_t vertexCount = positions.size() / 3; ///< float 3要素を1頂点として数える
        std::vector<Vertex3D> vertices;
        vertices.reserve(vertexCount);

        for (size_t i = 0; i < vertexCount; ++i)
        {
            Vertex3D vertex{};

            vertex.position = DirectX::SimpleMath::Vector3(
                positions[i * 3 + 0],
                positions[i * 3 + 1],
                positions[i * 3 + 2]
            );
            vertex.color = color;

            vertices.push_back(vertex);
        }
        return vertices;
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
	RegisterBoolProperty("DrawInputGeometry", "入力ジオメトリ描画", mDrawInputGeometry);
	RegisterBoolProperty("DrawNavMesh", "NavMesh描画", mDrawNavMesh);
	RegisterStringProperty("NavMeshFilePath", "NavMeshファイルのパス", mNavMeshFilePath, PropertyFlags::Serialize);
	RegisterBoolProperty("ExcludeOperableDoors", "開閉可能な扉を除外", mExcludeOperableDoors);
	RegisterFloatProperty("CellSize", "セルサイズ", mBuildSettings.cellSize, .01f, .01f, 2.0f);
	RegisterFloatProperty("CellHeight", "セル高さ", mBuildSettings.cellHeight, .01f, .01f, 2.0f);
	// AlphaSceneはステージを約5倍に拡大しているため、机の高さが約12、敵の目の高さが19、ドアが約34になる。
	// 敵が机の下をくぐれないよう、その高さより大きいAgentHeightを設定できる上限にする。
	// 上限はJSONの読み込み時にも値を切り詰めるため、Inspectorだけでなく保存した値にも効く。
	RegisterFloatProperty("AgentHeight", "エージェント高さ", mBuildSettings.agentHeight, .1f, 0.0f, 100.0f);
	// 敵のカプセルの半径（約4.2）より少し大きい値を設定できるよう、高さと同じく拡大後の大きさに合わせる。
	RegisterFloatProperty("AgentRadius", "エージェント半径", mBuildSettings.agentRadius, .05f, 0.0f, 20.0f);
	RegisterFloatProperty("AgentMaxClimb", "最大段差", mBuildSettings.agentMaxClimb, .05f, 0.0f, 5.0f);
	RegisterFloatProperty("AgentMaxSlope", "最大登坂角", mBuildSettings.agentMaxSlope, 1.0f, 0.0f, 89.0f);
	RegisterFloatProperty("RegionMinSize", "最小領域サイズ", mBuildSettings.regionMinSize, 0.1f, 0.0f, 0.0f, PropertyFlags::Serialize);
	RegisterFloatProperty("RegionMergeSize", "領域結合サイズ", mBuildSettings.regionMergeSize, 0.1f, 0.0f, 0.0f, PropertyFlags::Serialize);
	RegisterFloatProperty("EdgeMaxLength", "輪郭の最大長", mBuildSettings.edgeMaxLength, 0.1f, 0.0f, 0.0f, PropertyFlags::Serialize);
	RegisterFloatProperty("EdgeMaxError", "輪郭の許容誤差", mBuildSettings.edgeMaxError, 0.1f, 0.0f, 0.0f, PropertyFlags::Serialize);
	RegisterFloatProperty("DetailSampleDistance", "詳細メッシュのサンプル間隔", mBuildSettings.detailSampleDistance, 0.1f, 0.0f, 0.0f, PropertyFlags::Serialize);
	RegisterFloatProperty("DetailSampleMaxError", "詳細メッシュの許容誤差", mBuildSettings.detailSampleMaxError, 0.1f, 0.0f, 0.0f, PropertyFlags::Serialize);
	RegisterIntProperty("VerticesPerPolygon", "ポリゴンの最大頂点数", mBuildSettings.verticesPerPolygon, 1.0f, 0, 0, PropertyFlags::Serialize);


}

NavMeshSurface::~NavMeshSurface()
{
	// NavMeshはシーンの床の形から作ったもので、シーンごとに違う。
	// 残したまま次のシーンへ移ると、敵が前のシーンの床の形で経路を探してしまうため、読み込んだこのComponentが消えるときに一緒に消す。
	// NavigationSystemはNavMeshを差し替えるたびに世代番号を進めるので、記録した世代と今の世代が同じなら、今のNavMeshは自分が読み込んだ物と分かる。
	// 違う場合は別のNavMeshSurfaceが読み込み直していて、そのNavMeshは今も使われているため消さない。
	// 一度も読み込んでいない場合（ロード中に取り消された作りかけのシーンなど）はnulloptで一致しないため、今動いているシーンのNavMeshを消さずに済む。
	NavigationSystem& navigation = NavigationSystem::GetInstance();
	if (mOwnedNavMeshGeneration == navigation.GetNavMeshGeneration())
	{
		navigation.Clear();
	}
}

/** @brief EditからPlayへ切り替えた場合も、障害物の有効状態をゲーム中の経路探索へ反映する */
void NavMeshSurface::StartRuntime()
{
	InitDebugVisuals();
    RefreshObstacleBlocks();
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
    if (NavigationSystem::GetInstance().LoadNavMesh(mNavMeshFilePath))
    {
        // 読み込みに成功すると世代番号が進むため、その番号を自分が読み込んだNavMeshの目印として覚え、破棄するときに使う。
        mOwnedNavMeshGeneration = NavigationSystem::GetInstance().GetNavMeshGeneration();
        RefreshObstacleBlocks();
    }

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
 * @brief 静的な形状と障害物の遮断範囲をベイクし、シーンで使うNavMeshを保存する
 * @return ベイクと保存に成功した場合はtrue
 */
bool NavMeshSurface::Build()
{
    //シーン内のナビメッシュ元を集める
    std::vector<NavigationBuildSource> source{};
    std::vector<NavigationObstacleVolume> obstacles;

    const bool correctResult = CollectBuildSource(source, obstacles);
    if (!correctResult)
    {
        std::cerr << "CollectBuildSource failed" << std::endl;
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
        std::cerr << "CollectGeometry failed" << std::endl;

        return false;
    }

    //Recast／DetourのNavMeshを生成する
    // 敵の立ち位置を基準点として渡し、そこから歩いてたどれない外の地面などは焼かない。
    const bool recastResult = NavigationSystem::GetInstance().Build(vertices, indices, mBuildSettings, CollectSeedPositions(), obstacles);
    if (!recastResult)
    {
        std::cerr << "Recast heightfield build failed."  << std::endl;

        return false;
    }
    // ベイクしたNavMeshも、読み込んだときと同じく自分の物として覚え、このComponentを消したときに一緒に消す。
    mOwnedNavMeshGeneration = NavigationSystem::GetInstance().GetNavMeshGeneration();


    RefreshObstacleBlocks();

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

        //ビルド済みのNavMeshのデバッグ表示を作る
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

    return resultSave;
}

/**
 * @brief Recast入力形状とビルド済みのNavMeshをデバッグ描画する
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

    // ビルド済みのNavMeshポリゴンの輪郭を線分として描画する。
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
 * @brief 静的な形状と、障害物が実行時に塞ぐ範囲を別々に集める
 * @param outSources Recast入力へ使用するメッシュとワールド行列の配列
 * @param outObstacles 床を切り分ける障害物の遮断範囲
 * @return 1件以上の有効な生成元を収集できた場合true
 */
bool NavMeshSurface::CollectBuildSource(std::vector<NavigationBuildSource>& outSources,
    std::vector<NavigationObstacleVolume>& outObstacles) const
{
    outSources.clear();
    outObstacles.clear();
    const Scene* currentScene = SceneManager::GetInstance().GetCurrentScene();
    if (!currentScene)
    {
        return false;
    }

    const std::vector<GameObject*> gameObjects = currentScene->GetRawCurrentSceneGameObjects();

    //障害物を収集する
    const std::vector<GameObject*> obstacleRoots = CollectObstacleVolumes(gameObjects, outObstacles);

    // 子に分かれた障害物の形状も範囲で置き換える。
    const std::unordered_set<const GameObject*> obstacleObjects = CollectObstacleHierarchy(obstacleRoots);

    //NavMeshに使用するメッシュを取得
    for (GameObject* gameObject : gameObjects)
    {
        if (!ShouldBakeMesh(gameObject, obstacleObjects))
        {
            continue;
        }

        // StaticMeshがnullの項目もここでは弾かない。後のCollectGeometryが読み飛ばすため、
        // ここで弾くと、全メッシュがnullのときにどの段階の失敗として扱うかが変わってしまう。
        MeshRenderer* meshRenderer = gameObject->GetComponent<MeshRenderer>();
        Transform* transform = gameObject->GetComponent<Transform>();

        NavigationBuildSource source{};
        source.mesh = meshRenderer->GetStaticMesh();
        source.worldMatrix = transform->GetMutableWorldMatrix();
        outSources.push_back(source);
    }

    return !outSources.empty();

}

std::vector<GameObject*> NavMeshSurface::CollectObstacleVolumes(
    const std::vector<GameObject*>& gameObjects, std::vector<NavigationObstacleVolume>& outObstacles) const
{
    std::vector<GameObject*> obstacleRoots;
    for (GameObject* gameObject : gameObjects)
    {
        const NavMeshObstacle* obstacle = gameObject->GetComponent<NavMeshObstacle>();
        if (!obstacle || !obstacle->IsEnabled() || !gameObject->IsActive() || gameObject->IsDestroyed())
        {
            continue;
        }

        // 輪郭が空になる障害物も、形を焼くと床が消えるため、範囲の有無に関係なく除外の対象にする。
        obstacleRoots.push_back(gameObject);
        NavigationObstacleVolume volume = obstacle->GetWorldVolume(mBuildSettings.agentRadius);
        if (!volume.footprint.empty())
        {
            outObstacles.push_back(std::move(volume));
        }
    }
    return obstacleRoots;
}

bool NavMeshSurface::ShouldBakeMesh(const GameObject* gameObject, const std::unordered_set<const GameObject*>& obstacleObjects) const
{
    // 障害物とその子孫の形は焼かない。焼くと障害物の下の床が消え、障害物がなくなっても通れるようにならない。
    if (!gameObject->IsActive() || gameObject->IsDestroyed() || obstacleObjects.contains(gameObject))
    {
        return false;
    }

    const MeshRenderer* meshRenderer = gameObject->GetComponent<MeshRenderer>();
    const Transform* transform = gameObject->GetComponent<Transform>();

    // MeshRendererが無い・無効なものと、移動する小物など静的な歩行面を変えるべきでないメッシュはベイクに含めない。
    if (!meshRenderer || !meshRenderer->IsEnabled() || !meshRenderer->IsIncludedInNavMeshBake() || !transform)
    {
        return false;
    }


    //todoドアをそもそも使わないかもしれない
    if (mExcludeOperableDoors)
    {
        // 開閉できるドアを閉じた姿勢で焼くと、基準点から隣の部屋へ渡れず巡回範囲まで消えてしまう。
        // 初期状態で板により封鎖されたドアは、開閉可能な通路として扱わない。
        const DoorBehaviour* door = gameObject->GetComponent<DoorBehaviour>();
        const DoorBarricade* barricade = gameObject->GetComponent<DoorBarricade>();
        if (door && door->IsEnabled() && (!barricade || !barricade->IsEnabled() || barricade->IsCleared()))
        {
            return false;
        }
    }
    return true;
}

void NavMeshSurface::RefreshObstacleBlocks() const
{
    const Scene* currentScene = SceneManager::GetInstance().GetCurrentScene();
    if (!currentScene)
    {
        return;
    }
    for (GameObject* object : currentScene->GetRawCurrentSceneGameObjects())
    {
        if (NavMeshObstacle* obstacle = object->GetComponent<NavMeshObstacle>())
        {
            obstacle->RefreshBlock();
        }
    }
}

std::vector<DirectX::SimpleMath::Vector3> NavMeshSurface::CollectSeedPositions() const
{
    std::vector<DirectX::SimpleMath::Vector3> seedPositions;
    Scene* currentScene = SceneManager::GetInstance().GetCurrentScene();
    if (!currentScene)
    {
        return seedPositions;
    }

    for (GameObject* gameObject : currentScene->GetRawCurrentSceneGameObjects())
    {
        NavMeshAgent* agent = gameObject->GetComponent<NavMeshAgent>();
        Transform* transform = gameObject->GetComponent<Transform>();

        // 無効なキャラクターはNavMeshの上を歩かないため、その周りだけを残す理由が無い。
        if (!gameObject->IsActive() || !agent || !agent->IsEnabled() || !transform)
        {
            continue;
        }
        seedPositions.push_back(transform->GetWorldPosition());
    }
    return seedPositions;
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
    mNavMeshDebugLineIndices = std::move(lineIndices);
    mNavMeshDebugTriangleIndices = std::move(triangleIndices);

    // 塗りつぶし用インデックスをGPUへ転送する。
    mNavMeshDebugTriangleIndexBuffer.Create(mNavMeshDebugTriangleIndices);

    //NavMeshは水色で表示
    mNavMeshDebugVertices = ToDebugVertices(vertices, mNavMeshColor);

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

    const size_t vertexCount = vertices.size() / 3; ///< float 3要素を1頂点として数える。後でインデックスの範囲確認にも使う

    // 緑色で描画する
    mDebugVertices = ToDebugVertices(vertices, DirectX::SimpleMath::Color(0.0f, 1.0f, 0.0f, 1.0f));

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
	if (ImGui::Button("NavMeshをベイク"))
	{
		Build();
	}
}
