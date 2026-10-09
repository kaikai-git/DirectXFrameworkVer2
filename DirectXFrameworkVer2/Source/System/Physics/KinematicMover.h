#pragma once
#include "Physics.h"
#include "Collider.h"

class CapsuleCollider;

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

private:
    // 複数面の補正を許しつつ、解消できない重なりや角で反復し続けないようにする。
    static constexpr int MaxPenetrationIterations = 4;
    static constexpr int MaxSlideIterations = 4;
    // 極小の移動・方向や浅い重なりを誤差として扱い、補正の不安定化を防ぐ。
    static constexpr float MinMoveSquared = 1.0e-10f;
    static constexpr float PenetrationEpsilon = 0.0001f;
    // 既接触面への進入判定では、射影後の丸め誤差だけで角停止しないようにする。
    static constexpr float ContactNormalEpsilon = 1.0e-6f;
    // 従来コメントアウトされていた描画・ログは、分割後も無効のまま維持する。
    static constexpr bool EnableMoveDebug = false;

    /**
     * @brief 最も深い重なりを反復して押し出し、移動開始時のめり込みを解消する
     * @param movingCapsule 移動対象のカプセル
     * @param startWorld 回転とスケールを引き継ぐ移動開始時のワールド行列
     * @param owner 自己衝突判定から除外するGameObject
     * @param layerMask 衝突判定対象のレイヤー
     * @param skinWidth 押し出し後の再接触を防ぐための非負の隙間
     * @param resolvedPosition めり込み補正を反映する仮想位置
     * @param result 衝突情報と補正回数を記録する移動結果
     */
    static void ResolveInitialPenetration(
        const CapsuleCollider& movingCapsule,
        const DirectX::SimpleMath::Matrix& startWorld,
        GameObject* owner, LayerMask layerMask, float skinWidth,
        DirectX::SimpleMath::Vector3& resolvedPosition, Physics::MoveResult& result);

    /**
     * @brief CapsuleCastで移動を制限し、壁スライドと既接触面による角停止を解決する
     * @param movingCapsule 移動対象のカプセル
     * @param startWorld 回転とスケールを引き継ぐ移動開始時のワールド行列
     * @param requestedMove 水平成分を移動解決に使用する要求移動量
     * @param owner 自己衝突判定から除外するGameObject
     * @param layerMask 衝突判定対象のレイヤー
     * @param skinWidth 衝突面の手前に確保する非負の隙間
     * @param resolvedPosition 初期めり込み補正後の位置を受け取り、移動結果を反映する仮想位置
     * @param result 衝突情報とSweep回数を記録する移動結果
     */
    static void ResolveSweepAndSlide(
        const CapsuleCollider& movingCapsule,
        const DirectX::SimpleMath::Matrix& startWorld,
        const DirectX::SimpleMath::Vector3& requestedMove,
        GameObject* owner, LayerMask layerMask, float skinWidth,
        DirectX::SimpleMath::Vector3& resolvedPosition, Physics::MoveResult& result);

    /**
     * @brief デバッグ出力が有効な場合に、要求移動と衝突解決結果を描画・記録する
     * @param result 最終位置と実移動量が確定した移動結果
     */
    static void DrawMoveDebug(const Physics::MoveResult& result);
};
