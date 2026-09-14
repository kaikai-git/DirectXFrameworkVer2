#pragma once
#include "Physics.h"
#include "Collider.h"
class KinematicMover
{
public:
    /**
     * @brief Colliderを仮想的に移動させ、めり込み補正と壁スライドを含む結果を返す
     * @param collider 移動対象のCollider
     * @param startWorld 移動開始時のワールド行列
     * @param requestedMove 要求された移動量
     * @param owner 自己衝突判定から除外するGameObject
     * @param layerMask 衝突判定対象のレイヤー
     * @param skinWidth 衝突面との間に確保する隙間
     * @return 衝突解決後の位置と移動量
     */
    static Physics::MoveResult Move(
        const Collider& collider,
        const DirectX::SimpleMath::Matrix& startWorld,
        const DirectX::SimpleMath::Vector3& requestedMove,
        GameObject* owner = nullptr,
        LayerMask layerMask = ALL_LAYER_MASK,
        float skinWidth = 0.05f);
};
