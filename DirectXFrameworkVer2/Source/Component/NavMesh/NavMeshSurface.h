#pragma once
#include "Component.h"
#include "IndexBuffer.h"
#include "Mesh.h"
#include "Shader.h"
#include "VertexBuffer.h"
#include "NavigationBuildSetting.h"
#include "NavigationObstacleVolume.h"
#include <optional>
#include <string>
#include <unordered_set>
#include <vector>

struct NavigationBuildSource;
/**
 * @brief NavMeshを生成するステージに対してアタッチする
 */
class NavMeshSurface : public Component
{
	DECLARE_COMPONENT(NavMeshSurface)


private:
    std::string mNavMeshFilePath = "assets/NavMesh/Stage.navmesh";
    NavigationBuildSetting mBuildSettings; ///< RecastでNavMeshを生成するときの各種設定
    bool mExcludeOperableDoors = false;
    // このComponentが読み込み・ベイクしたNavMeshの世代番号（NavigationSystem::GetNavMeshGeneration）。
    // 破棄するときに、NavigationSystemのNavMeshがまだ自分の物かを見分けるために使う。一度も読み込んでいなければnullopt
    std::optional<unsigned int> mOwnedNavMeshGeneration;

    Shader mDebugShader; ///< 入力ジオメトリとNavMeshのデバッグ描画に使用するシェーダー
	bool mDebugInitialized = false;
	/** @brief EditとPlayで共通のNavMesh表示資源を一度だけ準備する */
	void InitDebugVisuals();

    // Recastへ渡す入力ジオメトリのデバッグ描画用データ
    bool mDrawInputGeometry = true;                    ///< 入力ジオメトリの辺を描画するか
    bool mHasDebugMesh = false;                        ///< 入力ジオメトリ用GPUバッファが生成済みか
    std::vector<unsigned int> mDebugLineIndices;       ///< 入力三角形の辺を表す線分インデックス
    VertexBuffer<Vertex3D> mDebugVertexBuffer;        ///< 入力ジオメトリの頂点バッファ
    std::vector<Vertex3D> mDebugVertices;             ///< 入力ジオメトリのデバッグ描画用頂点
    IndexBuffer mDebugIndexBuffer;                     ///< 入力ジオメトリの線分インデックスバッファ

    // Detour NavMeshのデバッグ描画用データ
    bool mDrawNavMesh = true;                          ///< NavMeshのデバッグ形状を描画するか
    bool mHasNavMeshDebugMesh = false;                 ///< NavMesh用GPUバッファが生成済みか
    std::vector<Vertex3D> mNavMeshDebugVertices;      ///< NavMeshのデバッグ描画用頂点
    std::vector<unsigned int> mNavMeshDebugLineIndices;///< NavMeshポリゴンの輪郭線を表すインデックス
    std::vector<unsigned int> mNavMeshDebugTriangleIndices; ///< NavMeshの塗りつぶし面を表す三角形インデックス
    IndexBuffer mNavMeshDebugTriangleIndexBuffer;      ///< 塗りつぶし面用のインデックスバッファ
    VertexBuffer<Vertex3D> mNavMeshDebugVertexBuffer; ///< NavMeshの頂点バッファ
    IndexBuffer mNavMeshDebugIndexBuffer;              ///< NavMeshの輪郭線用インデックスバッファ
    DirectX::SimpleMath::Color mNavMeshColor{ 0.0f,1.0f,1.0f, 0.4f}; //NavMeshの塗りつぶし色

    bool CollectBuildSource(std::vector<NavigationBuildSource>& outSources, std::vector<NavigationObstacleVolume>& outObstacles) const;

    /**
     * @brief 有効な障害物（NavMeshObstacle）の遮断範囲を集める
     *
     * 障害物の形はNavMeshに焼かず、この範囲で床を切り分ける。範囲の輪郭が空になった障害物も、
     * 形を焼かないよう戻り値には含める。
     * @param gameObjects シーン内のGameObject
     * @param outObstacles 障害物ごとの遮断範囲の追加先
     * @return 有効なNavMeshObstacleを持つGameObject
     */
    std::vector<GameObject*> CollectObstacleVolumes(
        const std::vector<GameObject*>& gameObjects, std::vector<NavigationObstacleVolume>& outObstacles) const;

    /**
     * @brief GameObjectのメッシュを、NavMeshの静的な形として焼くか判定する
     * @param gameObject 判定するGameObject
     * @param obstacleObjects 障害物とその子孫。形を焼かずに遮断範囲で置き換える
     * @return 焼く場合はtrue
     */
    bool ShouldBakeMesh(const GameObject* gameObject, const std::unordered_set<const GameObject*>& obstacleObjects) const;

    /** @brief シーン内の障害物を、新しく読み込んだ、またはベイクした歩行面に登録する */
    void RefreshObstacleBlocks() const;

    /**
     * @brief NavMeshを残す基準点として、シーン内で有効なNavMeshAgentを持つキャラクターの位置を集める
     *
     * NavMeshの上を歩くのはNavMeshAgentを持つキャラクターだけなので、その立ち位置から歩いてたどれない場所は焼かずに済む。
     * @return 有効なNavMeshAgentを持つGameObjectのワールド座標
     */
    std::vector<DirectX::SimpleMath::Vector3> CollectSeedPositions() const;

    bool CreateNavMeshDebugMesh(); ///< ビルド済みのDetour NavMeshからデバッグ描画用バッファを生成する
    bool CreateInputGeometryDebugMesh(const std::vector<float>& vertices, const std::vector<int>& indices); ///< Recast入力形状からデバッグ描画用バッファを生成する
public:
    NavMeshSurface(GameObject* owner, int updateOrder = 1000); ///< 不透明なステージ描画後にNavMeshを重ねるため、既定描画順を1000にする
    /**
     * @brief このComponentが読み込んだNavMeshが、まだNavigationSystemに残っていれば破棄する
     *
     * 後から別のNavMeshSurfaceが読み込み直していた場合や、一度も読み込んでいない場合は、そのNavMeshを使っている他のComponentのために残す。
     */
    ~NavMeshSurface() override;
    void StartRuntime()override;
	void StartEditor() override;
    const NavigationBuildSetting& GetBuildSetting() const { return mBuildSettings; } ///< 現在のNavMesh生成設定を取得する
    bool Build(); ///< 所有GameObjectのメッシュからRecast／Detour NavMeshを生成する
    void DrawDebug(Renderer* renderer) override; ///< 入力形状およびNavMeshをデバッグ描画する
    DebugDrawCategory GetDebugDrawCategory() const override { return DebugDrawCategory::NavMesh; }
    void DebugComponent() override; ///< InspectorへNavMesh設定とビルド操作を表示する
};
