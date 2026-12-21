#include "PolygonMath.h"
#include "MathUtility.h"
#include <algorithm>

using DirectX::SimpleMath::Vector2;

namespace
{
    // 余白を広げるときの分母（1 + 隣り合う辺の単位法線のDot）がこれ以下なら、辺がほぼ折り返す鋭い角とみなす。
    // そのまま割るとオフセットが極端に長くなるため、この値を境に片側の法線だけを使う計算へ切り替える。
    constexpr float CornerEpsilon = 0.0001f;
}

namespace PolygonMath
{
    std::vector<Vector2> BuildConvexHull(std::array<Vector2, 8> points)
    {
        // アンドリューのモノトーンチェーン法。点をX、同じならYの小さい順に並べ、下側と上側の輪郭を別々に作ってつなぐ。
        std::sort(points.begin(), points.end(), [](const Vector2& a, const Vector2& b)
        {
                if (a.x == b.x)
                {
                    return a.y < b.y;
                }

                return a.x < b.x;
        });

        std::vector<Vector2> hull;
        hull.reserve(points.size() * 2);

        //新しい頂点を追加する際に、凸包に不要な頂点を削除する
        //firstより前の頂点は削除しない。上側の輪郭を作るときに、下側の輪郭まで削らないための境目
        const auto append = [&](const Vector2& point, std::size_t first)
        {
             //頂点が2つ以上あるか確認する
            while (hull.size() >= first + 2)
            {
                const Vector2 edge = hull.back() - hull[hull.size() - 2];
                const Vector2 offset = point - hull.back();
                // 左折する頂点だけを残すと、内側の点を結んで障害物の端が欠けることを防ぐ。
                // 外積が正なら左折。0（一直線）も削除するため、一直線上の途中の点は輪郭に残らない。
                if (MathUtility::Cross2D(edge, offset) > 0.0f)
                {
                    break;
                }

                //右折または直進する場合は、最後に追加した頂点を削除
                hull.pop_back();
            }

            //新しい頂点を追加
            hull.push_back(point);
        };

        //下側の輪郭を左から右へ作成する
        for (const Vector2& point : points)
        {
            append(point, 0);
        }

        //上側の輪郭を右から左へ作成する
        const std::size_t upperStart = hull.size() - 1;     //下側の輪郭の最後の頂点を、上側の輪郭の開始地点として記録
        for (auto point = points.rbegin() + 1; point != points.rend(); ++point)
        {
            append(*point, upperStart);
        }
        hull.pop_back();    //最後に追加される始点は先頭の頂点と重複するため削除する
        return hull;
    }

    std::vector<Vector2> OffsetConvexPolygon(const std::vector<Vector2>& polygon, float distance)
    {
        std::vector<Vector2> offsetPolygon;
        offsetPolygon.reserve(polygon.size());

        for (std::size_t i = 0; i < polygon.size(); ++i)
        {
            const Vector2& current = polygon[i];
            const Vector2 incoming = current - polygon[(i + polygon.size() - 1) % polygon.size()];
            const Vector2 outgoing = polygon[(i + 1) % polygon.size()] - current;
            // 反時計回りの多角形では、辺ベクトル(x, y)を右へ90度回した(y, -x)が外向きの法線になる。
            Vector2 incomingNormal(incoming.y, -incoming.x);
            Vector2 outgoingNormal(outgoing.y, -outgoing.x);
            // 後続のDotを2辺のなす角の余弦として扱えるよう、法線を単位ベクトルにそろえる。
            incomingNormal.Normalize();
            outgoingNormal.Normalize();
            // 単位法線の和を二等分線に使い、両辺から余白ぶん離れた交点を求める。
            // 移動量をk(n1 + n2)とおき、どちらの辺からの距離もdistanceになる条件を解くと、k = distance / (1 + n1・n2)となる。
            // 極端に鋭い角では分母がゼロに近づくため、長い突起を避けて一方の辺の法線を使う。
            const float denominator = 1.0f + incomingNormal.Dot(outgoingNormal);
            Vector2 offset;

            if (denominator > CornerEpsilon)
            {
                offset = (incomingNormal + outgoingNormal) * (distance / denominator);
            }
            else
            {
                offset = outgoingNormal * distance;
            }

            offsetPolygon.push_back(current + offset);
        }
        return offsetPolygon;
    }

    bool IsPointInConvexPolygon(const Vector2& point, const std::vector<Vector2>& polygon)
    {
        // 反時計回りの凸多角形では、全ての辺の左側にある点だけが内側に含まれる。
        // 外積が0の点（辺の上）は内側として扱う。判定を変えると障害物の足元に含まれるマスが変わるため、比較は< 0のまま保つ。
        for (std::size_t i = 0; i < polygon.size(); ++i)
        {
            const Vector2& vertex = polygon[i];
            const Vector2 edge = polygon[(i + 1) % polygon.size()] - vertex;
            const Vector2 offset = point - vertex;

            //外積が負になる辺を1つでも発見したら、その辺の右側（外側）にある
            if (MathUtility::Cross2D(edge, offset) < 0.0f)
            {
                return false;
            }
        }
        return true;
    }
}
