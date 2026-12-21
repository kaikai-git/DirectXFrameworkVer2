#include "CollisionMath.h"
#include "MathUtility.h"
#include <algorithm>
#include <cmath>
#include <limits>

namespace CollisionMath
{
    bool TryTransformRayToLocal(
        const Physics::Ray& ray,
        const DirectX::SimpleMath::Matrix& world,
        DirectX::SimpleMath::Vector3& outLocalOrigin,
        DirectX::SimpleMath::Vector3& outLocalSegment)
    {
        using namespace DirectX::SimpleMath;

        if (ray.distance <= 0.0f || ray.direction.LengthSquared() <= MathUtility::ZeroEpsilon)
        {
            return false;
        }

        // 逆行列を作れないTransformでは、レイをローカル空間へ変換できない。
        // 0.01倍の配置は行列式が1e-6になるため、ZeroEpsilon以下で断ると見えている物にレイが当たらなくなる。
        // 逆行列が作れない（行列式が0か非数）場合だけ除く。
        const float determinant = world.Determinant();
        if (determinant == 0.0f || !std::isfinite(determinant))
        {
            return false;
        }

        Vector3 worldDirection = ray.direction;
        worldDirection.Normalize();

        // 方向ではなく始点と終点を変換する。線分上の比率tは変換の前後で変わらないため、
        // 回転・拡縮されたTransformでもローカル空間の交差結果をワールド距離へ戻せる。
        const Matrix inverseWorld = world.Invert();
        outLocalOrigin = Vector3::Transform(ray.origin, inverseWorld);
        const Vector3 worldRayEnd = ray.origin + worldDirection * ray.distance;
        const Vector3 localRayEnd = Vector3::Transform(worldRayEnd, inverseWorld);
        outLocalSegment = localRayEnd - outLocalOrigin;
        return true;
    }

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
        DirectX::SimpleMath::Vector3& direction, float& depth)
    {
        using namespace DirectX::SimpleMath;
        direction = Vector3::Zero;
        depth = 0.0f;
        if (capsule.radius <= 0.0f) return false;

        const Matrix rotation = Matrix::CreateFromQuaternion(Quaternion(box.Orientation));
        const Vector3 center(box.Center), extents(box.Extents);
        const Vector3 a = Vector3::TransformNormal(capsule.bottom - center, rotation.Transpose());
        const Vector3 b = Vector3::TransformNormal(capsule.top - center, rotation.Transpose());
        float rate;
        Vector3 segmentPoint, boxPoint;
        const float distance = std::sqrt(SegmentAABBDistanceSquared(
            a, b, -extents, extents, rate, segmentPoint, boxPoint));
        if (distance >= capsule.radius) return false;

        Vector3 localDirection;
        if (distance > MathUtility::ZeroEpsilon)
        {
            // 中心線が箱の外にある場合、最近点の差が分離方向となる。
            localDirection = (segmentPoint - boxPoint) / distance;
            depth = capsule.radius - distance;
        }
        else
        {
            // 中心線が箱を貫く場合は最近点が一致する。箱と線分の差形状の面法線
            // （箱の3軸と各軸×線分）へ投影し、線分全体と半径を分離できる距離を比較する。
            // 交点1個から面までの距離では、長いカプセルの反対側が箱内に残ってしまう。
            const Vector3 segment = b - a;
            const Vector3 axes[] = { Vector3::UnitX, Vector3::UnitY, Vector3::UnitZ,
                Vector3::UnitX.Cross(segment), Vector3::UnitY.Cross(segment),
                Vector3::UnitZ.Cross(segment) };
            depth = (std::numeric_limits<float>::max)();
            for (Vector3 axis : axes)
            {
                if (axis.LengthSquared() <= MathUtility::ZeroEpsilon) continue;
                // 各軸の投影長を距離として比較できるよう、候補軸を単位ベクトルにそろえる。
                axis.Normalize();
                const float boxExtent = std::fabs(axis.x) * extents.x +
                    std::fabs(axis.y) * extents.y + std::fabs(axis.z) * extents.z;
                const float p = a.Dot(axis), q = b.Dot(axis);
                const float positive = boxExtent - (std::min)(p, q) + capsule.radius;
                const float negative = boxExtent + (std::max)(p, q) + capsule.radius;
                if (positive < depth) { depth = positive; localDirection = axis; }
                if (negative < depth) { depth = negative; localDirection = -axis; }
            }
        }
        direction = Vector3::TransformNormal(localDirection, rotation);
        // Physics側で押し出し距離と独立した方向として扱えるよう、ワールド法線を正規化する。
        direction.Normalize();
        return true;
    }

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
        DirectX::SimpleMath::Vector3& direction, float& depth)
    {
        using namespace DirectX::SimpleMath;
        direction = Vector3::Zero;
        depth = 0.0f;
        if (first.radius < 0.0f || second.radius < 0.0f) return false;
        Vector3 normal;
        float distance;
        const float radius = first.radius + second.radius;
        if (!CapsuleOverlapsCapsule(first, second, &normal, nullptr, &distance) ||
            distance >= radius) return false;
        if (distance > MathUtility::ZeroEpsilon)
        {
            // 重なりの深さを別途計算するため、接触法線を方向だけの値にそろえる。
            normal.Normalize();
            direction = normal;
            depth = radius - distance;
        }
        else
        {
            // 中心線が交差・一致する場合、両線分に垂直な方向へ分離する。
            // 平行線や球へ退化した場合も、固定した軸選択でゼロ除算と揺れを避ける。
            Vector3 a = first.top - first.bottom, b = second.top - second.bottom;
            // Cross積を純粋な方向として使うため、中心線の向きを単位ベクトルへそろえる。
            if (a.LengthSquared() > MathUtility::ZeroEpsilon) a.Normalize();
            if (b.LengthSquared() > MathUtility::ZeroEpsilon) b.Normalize();
            direction = a.Cross(b);
            if (direction.LengthSquared() <= MathUtility::ZeroEpsilon)
            {
                Vector3 axis = a.LengthSquared() > b.LengthSquared() ? a : b;
                direction = axis.LengthSquared() <= MathUtility::ZeroEpsilon ? Vector3::UnitX :
                    axis.Cross(std::fabs(axis.x) < 0.8f ? Vector3::UnitX : Vector3::UnitY);
            }
            // 投影による深さ計算の基準を一定にするため、選択した分離軸を単位化する。
            direction.Normalize();
            // 数値誤差で完全一致しない場合も、投影区間全体を分離する距離を使う。
            const float firstMin = (std::min)(first.bottom.Dot(direction), first.top.Dot(direction));
            const float secondMax = (std::max)(second.bottom.Dot(direction), second.top.Dot(direction));
            depth = radius + secondMax - firstMin;
        }
        return true;
    }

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
            if (std::fabs(direction) <= MathUtility::ZeroEpsilon)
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

    /**
     * @details
     * - 2本の中心線の最近点を求め、距離と半径の合計から接触を判定する
     * - 接触時は出力先が指定された場合だけ法線や接触位置を求める
     */
    bool CapsuleOverlapsCapsule(
        const Physics::Capsule& first,
        const Physics::Capsule& second,
        DirectX::SimpleMath::Vector3* outNormal,
        DirectX::SimpleMath::Vector3* outPosition,
        float* outSegmentDistance)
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
        if (a <= MathUtility::ZeroEpsilon)
        {
            // 1本目がほぼ点に退化している場合は、2本目側だけを最適化する。
            if (e > MathUtility::ZeroEpsilon) t = std::clamp(f / e, 0.0f, 1.0f);
        }
        else if (e <= MathUtility::ZeroEpsilon) s = std::clamp(-c / a, 0.0f, 1.0f);
        else
        {
            // denominatorが0に近いと線分が平行で割合を一意に決められないため、端点制約を優先する。
            const float denominator = a * e - b * b;
            if (denominator > MathUtility::ZeroEpsilon) s = std::clamp((b * f - c * e) / denominator, 0.0f, 1.0f);
            t = (b * s + f) / e;
            if (t < 0.0f) { t = 0.0f; s = std::clamp(-c / a, 0.0f, 1.0f); }
            else if (t > 1.0f) { t = 1.0f; s = std::clamp((b - c) / a, 0.0f, 1.0f); }
        }

        // 最近点間の距離が2つの半径の合計以下なら、膨らませた線分同士が重なっている。
        const Vector3 p1 = first.bottom + d1 * s, p2 = second.bottom + d2 * t;
        Vector3 normal = p1 - p2;
        if (outSegmentDistance) *outSegmentDistance = normal.Length();
        const float radius = first.radius + second.radius;
        const float distanceSquared = normal.LengthSquared();
        if (distanceSquared > radius * radius)
        {
            if (outNormal) *outNormal = normal;
            return false;
        }
        if (!outNormal && !outPosition) return true;

        // 中心線が完全に重なる場合は方向を定義できないため、ゼロの法線をそのまま扱う。
        if (distanceSquared > MathUtility::ZeroEpsilon) normal.Normalize();
        if (outNormal) *outNormal = normal;

        // 接触位置は2本目の中心線上の最近点から、2本目の半径分だけ法線方向へ移動した位置とする。
        if (outPosition) *outPosition = p2 + normal * second.radius;
        return true;
    }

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
        if (localNormal.LengthSquared() <= MathUtility::ZeroEpsilon)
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
        if (outNormal.LengthSquared() <= MathUtility::ZeroEpsilon) outNormal = Vector3::Up;
        outNormal.Normalize();
        outPosition = Vector3::Transform(localBoxPoint, rotation) + center;
        return true;
    }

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
        float& outDistance)
    {
        using namespace DirectX::SimpleMath;
        outDistance = 0.0f;
        if (ray.distance <= 0.0f || ray.direction.LengthSquared() <= MathUtility::ZeroEpsilon ||
            capsule.radius <= 0.0f)
        {
            return false;
        }

        // 交点パラメータをワールド距離として扱えるよう、レイ方向を単位ベクトルにそろえる。
        Vector3 direction = ray.direction;
        direction.Normalize();
        const Vector3 axis = capsule.top - capsule.bottom;
        const Vector3 origin = ray.origin - capsule.bottom;
        const float lengthSquared = axis.LengthSquared();

        // レイ開始点がカプセル内部なら、交点距離は0として即座に返す。
        const float rate = lengthSquared > MathUtility::ZeroEpsilon
            ? std::clamp(origin.Dot(axis) / lengthSquared, 0.0f, 1.0f) : 0.0f;
        if ((origin - axis * rate).LengthSquared() <= capsule.radius * capsule.radius)
        {
            return true;
        }

        float nearest = (std::numeric_limits<float>::max)();
        auto sphereHit = [&](const Vector3& sphereCenter)
        {
            // 上下の半球を球として解き、レイ正方向の最短交点だけを候補にする。
            const Vector3 offset = ray.origin - sphereCenter;
            const float b = offset.Dot(direction);
            const float discriminant = b * b - offset.LengthSquared() + capsule.radius * capsule.radius;
            if (discriminant >= 0.0f)
            {
                const float t = -b - std::sqrt(discriminant);
                if (t >= 0.0f) nearest = (std::min)(nearest, t);
            }
        };
        sphereHit(capsule.bottom);
        sphereHit(capsule.top);

        if (lengthSquared > MathUtility::ZeroEpsilon)
        {
            // 円柱側は無限円柱との二次方程式を解いた後、中心線の有限区間内だけを採用する。
            const float axisDirection = axis.Dot(direction);
            const float axisOrigin = axis.Dot(origin);
            const float a = lengthSquared - axisDirection * axisDirection;
            const float b = lengthSquared * origin.Dot(direction) - axisOrigin * axisDirection;
            const float c = lengthSquared * (origin.LengthSquared() - capsule.radius * capsule.radius) - axisOrigin * axisOrigin;
            const float discriminant = b * b - a * c;
            if (a > MathUtility::ZeroEpsilon && discriminant >= 0.0f)
            {
                const float t = (-b - std::sqrt(discriminant)) / a;
                const float alongAxis = axisOrigin + t * axisDirection;
                if (t >= 0.0f && alongAxis >= 0.0f && alongAxis <= lengthSquared)
                {
                    nearest = (std::min)(nearest, t);
                }
            }
        }

        // 指定されたレイ区間の外にある交点は、衝突として扱わない。
        if (nearest > ray.distance) return false;
        outDistance = nearest;
        return true;
    }
}
