#pragma once
#include "Component.h"
#include "IndexBuffer.h"
#include "Mesh.h"
#include "Shader.h"
#include "VertexBuffer.h"
#include "NavigationBuildSetting.h"
/**
 * @brief NavMeshを生成するステージに対してアタッチする
 */
class NavMeshSurface : public Component
{

private:

    NavigationBuildSetting mBuildSettings;

    // Recast入力形状のデバッグ描画用データ
    Shader mDebugShader;

    //入力ジオメトリの描画デバッグ
    
    bool mDrawInputGeometry = true;
    bool mHasDebugMesh = false;
    std::vector<unsigned int> mDebugLineIndices;
    VertexBuffer<VERTEX_3D> mDebugVertexBuffer;
    std::vector<VERTEX_3D> mDebugVertices;
    IndexBuffer mDebugIndexBuffer;

    //NavMeshのデバッグ描画
    bool mDrawNavMesh = true;
    bool mHasNavMeshDebugMesh = false;
    std::vector<VERTEX_3D> mNavMeshDebugVertices;
    std::vector<unsigned int>mNavMeshDebugLineIndices;
    std::vector<unsigned int>mNavMeshDebugTriangleIndices;  
    IndexBuffer mNavMeshDebugTriangleIndexBuffer;
    bool mFillNavMesh = true;
    VertexBuffer<VERTEX_3D> mNavMeshDebugVertexBuffer;
    IndexBuffer mNavMeshDebugIndexBuffer;
 

    bool CreateNavMeshDebugMesh();
    bool CreateInputGeometryDebugMesh( const std::vector<float>& vertices, const std::vector<int>& indices); //入力メッシュのジオメトリ表示

public:
    NavMeshSurface(GameObject* owner, const int& updateOrder = 1000);

    const NavigationBuildSetting& GetBuildSetting()const { return mBuildSettings; }
    bool Build();
    void Draw(Renderer* renderer) override;
    void LoadComponent(const nlohmann::json& compJson)override;       //コンポーネント情報の読み込み
    nlohmann::json SaveComponent()override;                    //コンポーネント情報の保存
    void DebugComponent()override;
};

