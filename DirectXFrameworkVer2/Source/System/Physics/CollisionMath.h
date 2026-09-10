#pragma once

#include "Physics.h"
#include <DirectXCollision.h>

namespace CollisionMath
{
    /**
     * @brief 点とAABBの最近点間の距離の二乗を求める
     * @param point 判定する点
     * @param minBounds AABBの最小座標
     * @param maxBounds AABBの最大座標
     * @param outClosestPoint 点からAABBへ下ろした最近点の出力先
     * @return 点とAABBの最近点間の距離の二乗
     */
    float PointAABBDistanceSquared(
        const DirectX::SimpleMath::Vector3& point,
        const DirectX::SimpleMath::Vector3& minBounds,
        const DirectX::SimpleMath::Vector3& maxBounds,
        DirectX::SimpleMath::Vector3* outClosestPoint = nullptr);

    /**
     * @brief 線分とAABBの最近点間の距離の二乗を求める
     * @param start 線分の始点
     * @param end 線分の終点
     * @param minBounds AABBの最小座標
     * @param maxBounds AABBの最大座標
     * @param outSegmentRate 線分上の最近点の割合
     * @param outSegmentPoint 線分上の最近点の出力先
     * @param outBoxPoint AABB上の最近点の出力先
     * @return 線分とAABBの最近点間の距離の二乗
     */
    float SegmentAABBDistanceSquared(
        const DirectX::SimpleMath::Vector3& start,
        const DirectX::SimpleMath::Vector3& end,
        const DirectX::SimpleMath::Vector3& minBounds,
        const DirectX::SimpleMath::Vector3& maxBounds,
        float& outSegmentRate,
        DirectX::SimpleMath::Vector3& outSegmentPoint,
        DirectX::SimpleMath::Vector3& outBoxPoint);

    /**
     * @brief 2本のカプセルの中心線と半径から重なりを判定する
     * @param first 1本目のカプセル
     * @param second 2本目のカプセル
     * @param outNormal 2本目から1本目へ向かう接触法線の出力先
     * @param outPosition 2本目側の接触位置の出力先
     * @return カプセル同士が重なっている場合はtrue
     */
    bool CapsuleOverlapsCapsule(
        const Physics::Capsule& first,
        const Physics::Capsule& second,
        DirectX::SimpleMath::Vector3& outNormal,
        DirectX::SimpleMath::Vector3& outPosition);

    /**
     * @brief カプセルと回転付きBoxの重なりを判定する
     * @param capsule 判定するカプセル
     * @param box 判定するワールド空間のOBB
     * @param outNormal Box側からカプセル側へ向かう接触法線の出力先
     * @param outPosition Box上の接触位置の出力先
     * @return カプセルとBoxが重なっている場合はtrue
     */
    bool CapsuleOverlapsBox(
        const Physics::Capsule& capsule,
        const DirectX::BoundingOrientedBox& box,
        DirectX::SimpleMath::Vector3& outNormal,
        DirectX::SimpleMath::Vector3& outPosition);
}
