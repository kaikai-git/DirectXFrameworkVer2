#pragma once
#include "Component.h"
#include "NavigationObstacleVolume.h"
#include <optional>

/** @brief ベイク済みの歩行面を、固定オブジェクトのコライダーが通路を塞いでいる間だけ遮断する */
class NavMeshObstacle : public Component
{
    DECLARE_COMPONENT(NavMeshObstacle)

private:
    DirectX::SimpleMath::Vector3 mCenter{ 0.0f, 0.5f, 0.0f };
    DirectX::SimpleMath::Vector3 mSize{ 1.0f, 1.0f, 1.0f };
    float mExtraPadding = 0.0f;                                 //エージェントの半径に加えてさらに儲けたい幅
    bool mIsReleased = false;                                   
    std::optional<unsigned int> mRegisteredGeneration;          //どのバージョンのNavmeshに登録したか

public:
    explicit NavMeshObstacle(GameObject* owner, int updateOrder = 100);
    ~NavMeshObstacle() override;
    void StartRuntime() override;
    void UpdateRuntime(float deltaTime) override;
    void StartEditor() override;
    void UpdateEditor(float deltaTime) override;
    void DrawDebug(Renderer* renderer) override;
    void DebugComponent() override;
    DebugDrawCategory GetDebugDrawCategory() const override { return DebugDrawCategory::NavMesh; }

    /**
     * @brief ローカルの箱を変換し、床の切り分けと黄色い枠に共通のワールド範囲を得る
     * @param agentRadius ワールド単位のエージェント半径
     * @return 水平の凸輪郭と上下端。正の体積を持たない場合は空の輪郭
     */
    NavigationObstacleVolume GetWorldVolume(float agentRadius) const;

    /** @brief NavMeshの読み込みや再ベイク後に、現在の障害物の状態を新しいポリゴンへ反映する */
    void RefreshBlock();

    /** @brief 通路を塞いでいたコライダーを無効にした直後に呼び、この障害物の遮断をその場で解除する */
    void ReleaseBlock();
};
