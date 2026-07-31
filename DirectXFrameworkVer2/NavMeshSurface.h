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

    NavigationBuildSetting mBuildSettings; ///< RecastでNavMeshを生成するときの各種設定

    Shader mDebugShader; ///< 入力ジオメトリとNavMeshのデバッグ描画に使用するシェーダー

    // Recastへ渡す入力ジオメトリのデバッグ描画用データ
    bool mDrawInputGeometry = true;                    ///< 入力ジオメトリの辺を描画するか
    bool mHasDebugMesh = false;                        ///< 入力ジオメトリ用GPUバッファが生成済みか
    std::vector<unsigned int> mDebugLineIndices;       ///< 入力三角形の辺を表す線分インデックス
    VertexBuffer<VERTEX_3D> mDebugVertexBuffer;        ///< 入力ジオメトリの頂点バッファ
    std::vector<VERTEX_3D> mDebugVertices;             ///< 入力ジオメトリのデバッグ描画用頂点
    IndexBuffer mDebugIndexBuffer;                     ///< 入力ジオメトリの線分インデックスバッファ

    // Detour NavMeshのデバッグ描画用データ
    bool mDrawNavMesh = true;                          ///< NavMeshのデバッグ形状を描画するか
    bool mHasNavMeshDebugMesh = false;                 ///< NavMesh用GPUバッファが生成済みか
    std::vector<VERTEX_3D> mNavMeshDebugVertices;      ///< NavMeshのデバッグ描画用頂点
    std::vector<unsigned int> mNavMeshDebugLineIndices;///< NavMeshポリゴンの輪郭線を表すインデックス
    std::vector<unsigned int> mNavMeshDebugTriangleIndices; ///< NavMeshの塗りつぶし面を表す三角形インデックス
    IndexBuffer mNavMeshDebugTriangleIndexBuffer;      ///< 塗りつぶし面用のインデックスバッファ
    VertexBuffer<VERTEX_3D> mNavMeshDebugVertexBuffer; ///< NavMeshの頂点バッファ
    IndexBuffer mNavMeshDebugIndexBuffer;              ///< NavMeshの輪郭線用インデックスバッファ
    DirectX::SimpleMath::Color navMeshColor{ 0.0f,1.0f,1.0f, 0.4f}; //NavMeshの塗りつぶし色

    //経路探索のデバッグ用
    bool mDrawPath = true;                              ///< NavMeshの経路を描画するか
    bool mHasPathDebugMesh = false;                     ///< NavMesh経路用GPUバッファが生成済みか
    std::vector<VERTEX_3D> mPathDebugVertices;           ///<  経路上の座標と色
    std::vector<unsigned int> mPathDebugLineIndices;     ///<どの頂点同士を線で結ぶか
    VertexBuffer<VERTEX_3D> mPathDebugVertexBuffer;     ///<GPUへ送る頂点バッファ
    IndexBuffer mPathDebugIndexBuffer;                  ///<GPUへ送る線分インデックス

    bool CreateNavMeshDebugMesh(); ///< 完成したDetour NavMeshからデバッグ描画用バッファを生成する
    bool CreateInputGeometryDebugMesh(const std::vector<float>& vertices, const std::vector<int>& indices); ///< Recast入力形状からデバッグ描画用バッファを生成する
    bool CreatePathDebugMesh(const std::vector<DirectX::SimpleMath::Vector3>& pathPoints);      ///<経路を線分へ変換する
public:
    NavMeshSurface(GameObject* owner, const int& updateOrder = 1000); ///< 不透明なステージ描画後にNavMeshを重ねるため、既定描画順を1000にする

    const NavigationBuildSetting& GetBuildSetting() const { return mBuildSettings; } ///< 現在のNavMesh生成設定を取得する
    bool Build(); ///< 所有GameObjectのメッシュからRecast／Detour NavMeshを生成する
    void Draw(Renderer* renderer) override; ///< 入力形状およびNavMeshをデバッグ描画する
    void LoadComponent(const nlohmann::json& compJson) override; ///< JSONから生成設定と表示設定を読み込む
    nlohmann::json SaveComponent() override; ///< 生成設定と表示設定をJSONへ保存する
    void DebugComponent() override; ///< InspectorへNavMesh設定とビルド操作を表示する
};

