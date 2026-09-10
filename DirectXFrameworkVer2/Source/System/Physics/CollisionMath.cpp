#include "CollisionMath.h"
#include <algorithm>
#include <cmath>

namespace CollisionMath
{
    float PointAABBDistanceSquared(
        const DirectX::SimpleMath::Vector3& point,
        const DirectX::SimpleMath::Vector3& minBounds,
        const DirectX::SimpleMath::Vector3& maxBounds,
        DirectX::SimpleMath::Vector3* outClosestPoint)
    {
        // AABBの各軸へ点を投影すると、範囲内の座標はそのまま、範囲外の座標は面上へ制限される。
        // これにより、点からAABBへ下ろした垂線の足となる最近点を平方根なしで求められる。
        DirectX::SimpleMath::Vector3 closest(
            std::clamp(point.x, minBounds.x, maxBounds.x),
            std::clamp(point.y, minBounds.y, maxBounds.y),
            std::clamp(point.z, minBounds.z, maxBounds.z));

        // 呼び出し側が接触位置を必要とする場合だけ出力し、距離だけを使う問い合わせでは書き込みを省く。
        if (outClosestPoint) *outClosestPoint = closest;

        // 後続の比較では平方距離で十分なため、sqrtを避けて判定コストを抑える。
        return (point - closest).LengthSquared();
    }

    float SegmentAABBDistanceSquared(
        const DirectX::SimpleMath::Vector3& start,
        const DirectX::SimpleMath::Vector3& end,
        const DirectX::SimpleMath::Vector3& minBounds,
        const DirectX::SimpleMath::Vector3& maxBounds,
        float& outSegmentRate,
        DirectX::SimpleMath::Vector3& outSegmentPoint,
        DirectX::SimpleMath::Vector3& outBoxPoint)
    {
        const DirectX::SimpleMath::Vector3 segment = end - start;

        // 線分をstart + segment * t（0 <= t <= 1）で表し、AABBの各軸と交差するtの範囲を絞り込む。
        float intervalMin = 0.0f;
        float intervalMax = 1.0f;
        bool intersects = true;
        for (int axis = 0; axis < 3; ++axis)
        {
            const float origin = axis == 0 ? start.x : (axis == 1 ? start.y : start.z);
            const float direction = axis == 0 ? segment.x : (axis == 1 ? segment.y : segment.z);
            const float slabMin = axis == 0 ? minBounds.x : (axis == 1 ? minBounds.y : minBounds.z);
            const float slabMax = axis == 0 ? maxBounds.x : (axis == 1 ? maxBounds.y : maxBounds.z);
            if (std::fabs(direction) <= 0.000001f)
            {
                // この軸へほぼ平行な線分は軸方向に広がらないため、始点がスラブ外なら交差しない。
                if (origin < slabMin || origin > slabMax)
                {
                    intersects = false;
                    break;
                }
                continue;
            }

            // スラブの両面を通過するtを求め、3軸すべてに共通する区間だけを残す。
            const float inverseDirection = 1.0f / direction;
            const float first = (slabMin - origin) * inverseDirection;
            const float second = (slabMax - origin) * inverseDirection;
            intervalMin = (std::max)(intervalMin, (std::min)(first, second));
            intervalMax = (std::min)(intervalMax, (std::max)(first, second));
            if (intervalMin > intervalMax)
            {
                // どれか1軸でも共通区間がなくなれば、線分とAABBは交差しない。
                intersects = false;
                break;
            }
        }

        if (intersects)
        {
            // 線分が箱を通過している場合、最近距離は0であり、交差区間の開始点を代表位置にする。
            outSegmentRate = intervalMin;
            outSegmentPoint = start + segment * intervalMin;
            PointAABBDistanceSquared(outSegmentPoint, minBounds, maxBounds, &outBoxPoint);
            return 0.0f;
        }

        intervalMin = 0.0f;
        intervalMax = 1.0f;
        // 点とAABBの距離の二乗は線分上で凸関数なので、三分探索で
        // 最近点を求める。Rayを複数本飛ばす近似と違い、線分全体を評価する。
        for (int iteration = 0; iteration < 32; ++iteration)
        {
            const float first = intervalMin + (intervalMax - intervalMin) / 3.0f;
            const float second = intervalMax - (intervalMax - intervalMin) / 3.0f;
            const float firstDistance = PointAABBDistanceSquared(start + segment * first, minBounds, maxBounds, nullptr);
            const float secondDistance = PointAABBDistanceSquared(start + segment * second, minBounds, maxBounds, nullptr);
            if (firstDistance < secondDistance)
            {
                intervalMax = second;
            }
            else
            {
                intervalMin = first;
            }
        }

        outSegmentRate = (intervalMin + intervalMax) * 0.5f;
        outSegmentPoint = start + segment * outSegmentRate;
        return PointAABBDistanceSquared(outSegmentPoint, minBounds, maxBounds, &outBoxPoint);
    }

    bool CapsuleOverlapsCapsule(
        const Physics::Capsule& first,
        const Physics::Capsule& second,
        DirectX::SimpleMath::Vector3& outNormal,
        DirectX::SimpleMath::Vector3& outPosition)
    {
        using namespace DirectX::SimpleMath;

        // カプセルは中心線分を半径分だけ膨らませた形状なので、まず中心線分同士の最近点を求める。
        const Vector3 d1 = first.top - first.bottom;
        const Vector3 d2 = second.top - second.bottom;
        const Vector3 offset = first.bottom - second.bottom;

        // 2本の線分上の点をそれぞれbottom + d * s/tと表し、距離が最小になる割合を連立式で求める。
        const float a = d1.Dot(d1), e = d2.Dot(d2), b = d1.Dot(d2);
        const float c = d1.Dot(offset), f = d2.Dot(offset);
        float s = 0.0f, t = 0.0f;
        if (a <= 0.000001f)
        {
            // 1本目がほぼ点に退化している場合は、2本目側だけを最適化する。
            if (e > 0.000001f) t = std::clamp(f / e, 0.0f, 1.0f);
        }
        else if (e <= 0.000001f) s = std::clamp(-c / a, 0.0f, 1.0f);
        else
        {
            // denominatorが0に近いと線分が平行で割合を一意に決められないため、端点制約を優先する。
            const float denominator = a * e - b * b;
            if (denominator > 0.000001f) s = std::clamp((b * f - c * e) / denominator, 0.0f, 1.0f);
            t = (b * s + f) / e;
            if (t < 0.0f) { t = 0.0f; s = std::clamp(-c / a, 0.0f, 1.0f); }
            else if (t > 1.0f) { t = 1.0f; s = std::clamp((b - c) / a, 0.0f, 1.0f); }
        }

        // 最近点間の距離が2つの半径の合計以下なら、膨らませた線分同士が重なっている。
        const Vector3 p1 = first.bottom + d1 * s, p2 = second.bottom + d2 * t;
        outNormal = p1 - p2;
        const float radius = first.radius + second.radius;
        if (outNormal.LengthSquared() > radius * radius) return false;

        // 中心線が完全に重なる場合は方向を定義できないため、ゼロの法線をそのまま扱う。
        if (outNormal.LengthSquared() > 0.000001f) outNormal.Normalize();

        // 接触位置は2本目の中心線上の最近点から、2本目の半径分だけ法線方向へ移動した位置とする。
        outPosition = p2 + outNormal * second.radius;
        return true;
    }

    bool CapsuleOverlapsBox(
        const Physics::Capsule& capsule,
        const DirectX::BoundingOrientedBox& box,
        DirectX::SimpleMath::Vector3& outNormal,
        DirectX::SimpleMath::Vector3& outPosition)
    {
        using namespace DirectX::SimpleMath;

        // OBBの回転を逆変換してカプセルの中心線をBoxのローカル空間へ移す。
        // ローカル空間では回転付きBoxがAABBになるため、線分対AABBの距離問題として扱える。
        const Vector3 center(box.Center.x, box.Center.y, box.Center.z);
        const Quaternion orientation(box.Orientation.x, box.Orientation.y, box.Orientation.z, box.Orientation.w);
        const Matrix rotation = Matrix::CreateFromQuaternion(orientation);
        const Matrix inverseRotation = rotation.Transpose();
        const Vector3 localStart = Vector3::TransformNormal(capsule.bottom - center, inverseRotation);
        const Vector3 localEnd = Vector3::TransformNormal(capsule.top - center, inverseRotation);
        const Vector3 extents(box.Extents.x, box.Extents.y, box.Extents.z);
        const Vector3 minBounds = -extents;
        const Vector3 maxBounds = extents;

        float segmentRate = 0.0f;
        Vector3 localSegmentPoint;
        Vector3 localBoxPoint;
        const float distanceSquared = SegmentAABBDistanceSquared(
            localStart, localEnd, minBounds, maxBounds,
            segmentRate, localSegmentPoint, localBoxPoint);

        // カプセルは中心線分から半径以内の範囲なので、最近距離の平方が半径の平方以下なら接触する。
        if (distanceSquared > capsule.radius * capsule.radius)
        {
            return false;
        }

        Vector3 localNormal = localSegmentPoint - localBoxPoint;
        // 線分が箱の内部に入っている場合は最も近い面の外向き法線を使う。
        if (localNormal.LengthSquared() <= 0.000001f)
        {
            // 中心線分が箱の内部にあると最近点同士が一致して法線を作れないため、
            // 6面までの距離を比較して最も近い面の外向き法線を選ぶ。
            const Vector3 distanceToMin = localSegmentPoint - minBounds;
            const Vector3 distanceToMax = maxBounds - localSegmentPoint;
            int nearestFace = 0;
            float nearestDistance = distanceToMin.x;
            if (distanceToMax.x < nearestDistance)
            {
                nearestFace = 1;
                nearestDistance = distanceToMax.x;
            }
            if (distanceToMin.y < nearestDistance)
            {
                nearestFace = 2;
                nearestDistance = distanceToMin.y;
            }
            if (distanceToMax.y < nearestDistance)
            {
                nearestFace = 3;
                nearestDistance = distanceToMax.y;
            }
            if (distanceToMin.z < nearestDistance)
            {
                nearestFace = 4;
                nearestDistance = distanceToMin.z;
            }
            if (distanceToMax.z < nearestDistance)
            {
                nearestFace = 5;
            }
            const Vector3 faceNormals[6] =
            {
                Vector3(-1.0f, 0.0f, 0.0f),
                Vector3(1.0f, 0.0f, 0.0f),
                Vector3(0.0f, -1.0f, 0.0f),
                Vector3(0.0f, 1.0f, 0.0f),
                Vector3(0.0f, 0.0f, -1.0f),
                Vector3(0.0f, 0.0f, 1.0f)
            };
            localNormal = faceNormals[nearestFace];
        }

        // 判定はBoxローカル空間で行ったため、法線と接触位置をワールド空間へ戻して呼び出し側へ返す。
        localNormal.Normalize();
        outNormal = Vector3::TransformNormal(localNormal, rotation);
        if (outNormal.LengthSquared() <= 0.000001f) outNormal = Vector3::Up;
        outNormal.Normalize();
        outPosition = Vector3::Transform(localBoxPoint, rotation) + center;
        return true;
    }
}
