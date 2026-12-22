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
     * @param outNormal 2本目から1本目へ向かう接触法線の出力先。非接触時は最近点の差を返す。省略可
     * @param outPosition 接触時のみ書き込む2本目側の接触位置の出力先。省略可
     * @param outSegmentDistance 中心線間距離の出力先。不要な場合は省略できる
     * @return カプセル同士が重なっている場合はtrue
     */
    bool CapsuleOverlapsCapsule(
        const Physics::Capsule& first,
        const Physics::Capsule& second,
        DirectX::SimpleMath::Vector3* outNormal = nullptr,
        DirectX::SimpleMath::Vector3* outPosition = nullptr,
        float* outSegmentDistance = nullptr);

    /**
     * @brief カプセルとOBBの重なりを解消する押し出し方向と深さを求める
     * @param capsule 押し出し方向を求めるカプセル
     * @param box 衝突相手のワールド空間OBB
     * @param direction capsuleを分離する単位方向の出力先
     * @param depth 重なりを解消するための距離の出力先
     * @return カプセルとOBBが重なっている場合はtrue
     */
    bool CapsuleBoxPenetration(const Physics::Capsule& capsule,
        const DirectX::BoundingOrientedBox& box,
        DirectX::SimpleMath::Vector3& direction, float& depth);

    /**
     * @brief 2本のカプセルの重なりを解消する押し出し方向と深さを求める
     * @param first 押し出し方向を求めるカプセル
     * @param second 衝突相手のカプセル
     * @param direction firstを分離する単位方向の出力先
     * @param depth 重なりを解消するための距離の出力先
     * @return カプセル同士が重なっている場合はtrue
     */
    bool CapsuleCapsulePenetration(const Physics::Capsule& first,
        const Physics::Capsule& second,
        DirectX::SimpleMath::Vector3& direction, float& depth);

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

    /**
     * @brief レイとカプセルの交差を判定する
     * @param ray 判定するレイ
     * @param capsule 判定するワールド空間のカプセル
     * @param outDistance レイ開始位置から最初の交点までの距離
     * @return レイがカプセルと交差した場合はtrue
     */
    bool RaycastCapsule(
        const Physics::Ray& ray,
        const Physics::Capsule& capsule,
        float& outDistance);

    /**
     * @brief ワールド空間のレイ区間をTransformのローカル空間の線分へ変換する
     * @param ray 変換するレイ。距離が0以下や方向が無いレイは変換しない
     * @param world ローカル空間からワールド空間への変換行列
     * @param outLocalOrigin ローカル空間でのレイの始点
     * @param outLocalSegment ローカル空間でのレイの始点から終点までのベクトル
     * @return 変換できた場合はtrue。worldの行列式が0か非数で逆行列を作れない場合はfalse
     */
    bool TryTransformRayToLocal(
        const Physics::Ray& ray,
        const DirectX::SimpleMath::Matrix& world,
        DirectX::SimpleMath::Vector3& outLocalOrigin,
        DirectX::SimpleMath::Vector3& outLocalSegment);
}
