#pragma once
#include "../Render/VertexTypes.h"
#include "Physics/MathUtility.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <vector>

namespace OutlineGeometry
{
    // 通常描画用のメッシュは変更せず、輪郭用の頂点コピーの法線だけを変更する。
    //「背面法アウトライン用に、同じ位置にある頂点の法線を平均して、モデルが自然に外側へ膨らむようにする
    inline std::vector<Vertex3D> BuildVertices(const std::vector<Vertex3D>& source)
    {
        using DirectX::SimpleMath::Vector3;
        using Position = std::array<float, 3>;
        struct NormalGroup
        {
            std::vector<Vector3> directions;
            Vector3 smooth = Vector3::Zero;
        };
        std::map<Position, NormalGroup> groups;
        auto positionKey = [](const Vector3& p) { return Position{ p.x, p.y, p.z }; };

        // 座標が完全に一致する頂点だけをまとめる。近接した薄い面の表裏は結合せず、
        // 頂点順序とサブセットのオフセットも維持する。
        for (const Vertex3D& vertex : source)
        {
            NormalGroup& group = groups[positionKey(vertex.position)];
            const float lengthSquared = vertex.normal.LengthSquared();
            if (!std::isfinite(lengthSquared) || lengthSquared <= MathUtility::ZeroEpsilon) continue;
            const Vector3 normal = vertex.normal / std::sqrt(lengthSquared);

            // Assimp は三角形分割や UV 境界で法線を複製する場合があるため、
            // 同じ方向の法線は一度だけ数え、押し出し方向が偏らないようにする。
            const bool duplicate = std::any_of(group.directions.begin(), group.directions.end(),
                [&normal](const Vector3& n) { return (n - normal).LengthSquared() < MathUtility::ZeroEpsilon; });
            if (!duplicate)
            {
                group.directions.push_back(normal);
                group.smooth += normal;
            }
        }
        for (std::pair<const Position, NormalGroup>& entry : groups)
        {
            Vector3& normal = entry.second.smooth;
            // 正反対の法線や法線がない頂点は外向き方向を決められないため、
            // グループ全体を押し出さない。ゼロベクトルも正規化しない。
            if (normal.LengthSquared() > MathUtility::ZeroEpsilon) normal.Normalize();
            else normal = Vector3::Zero;
        }

        std::vector<Vertex3D> result = source;
        for (Vertex3D& vertex : result)
        {
            vertex.normal = groups.at(positionKey(vertex.position)).smooth;
        }
        return result;
    }
}
