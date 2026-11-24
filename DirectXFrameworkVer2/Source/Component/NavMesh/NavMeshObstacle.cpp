#include "NavMeshObstacle.h"
#include "BoxCollider.h"
#include "DebugDraw.h"
#include "GameObject.h"
#include "NavigationSystem.h"
#include "NavMeshSurface.h"
#include "Transform.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <imgui.h>

using DirectX::SimpleMath::Vector2;
using DirectX::SimpleMath::Vector3;

namespace
{
    /**
     * @brief 変換した箱の頂点から、水平面の凸包を反時計回りに組み立てる
     * @param points 箱の8頂点をXZ平面に射影した座標
     * @return 重複と一直線上の途中の点を除いた輪郭
     */
    std::vector<Vector2> BuildFootprint(std::array<Vector2, 8> points)
    {
        std::sort(points.begin(), points.end(), [](const Vector2& a, const Vector2& b)
        {
            return a.x == b.x ? a.y < b.y : a.x < b.x;
        });

        std::vector<Vector2> hull;
        hull.reserve(points.size() * 2);
        const auto append = [&](const Vector2& point, std::size_t first)
        {
            while (hull.size() >= first + 2)
            {
                const Vector2 edge = hull.back() - hull[hull.size() - 2];
                const Vector2 offset = point - hull.back();
                // 左折する頂点だけを残すと、内側の点を結んで家具の端が欠けることを防げる。
                if (edge.x * offset.y - edge.y * offset.x > 0.0f)
                {
                    break;
                }
                hull.pop_back();
            }
            hull.push_back(point);
        };
        for (const Vector2& point : points)
        {
            append(point, 0);
        }
        const std::size_t upperStart = hull.size() - 1;
        for (auto point = points.rbegin() + 1; point != points.rend(); ++point)
        {
            append(*point, upperStart);
        }
        hull.pop_back();
        return hull;
    }
}

/**
 * @brief 家具ごとに調整できるベイク範囲をInspectorとシーン保存へ登録する
 * @param owner 固定家具のGameObject
 * @param updateOrder コンポーネントの更新順序
 */
NavMeshObstacle::NavMeshObstacle(GameObject* owner, int updateOrder)
    : Component(owner, updateOrder)
{
    RegisterVector3Property("Center", "Center Offset", mCenter);
    RegisterVector3Property("Size", "Size (X Width, Y Height, Z Depth)", mSize, 0.1f, 0.001f, 100000.0f);
    RegisterFloatProperty("ExtraPadding", "Extra Padding (World)", mExtraPadding, 0.05f, 0.0f, 100000.0f);
}

/** @brief 家具そのものが破棄された場合も、その家具の遮断だけを解除する */
NavMeshObstacle::~NavMeshObstacle()
{
    if (mRegisteredGeneration)
    {
        ReleaseBlock();
    }
}

void NavMeshObstacle::StartRuntime()
{
    RefreshBlock();
}

void NavMeshObstacle::UpdateRuntime(float)
{
    RefreshBlock();
}

void NavMeshObstacle::StartEditor()
{
    RefreshBlock();
}

void NavMeshObstacle::UpdateEditor(float)
{
    RefreshBlock();
}

void NavMeshObstacle::RefreshBlock()
{
    auto& navigation = NavigationSystem::GetInstance();
    const auto generation = navigation.GetNavMeshGeneration();
    if (mRegisteredGeneration && *mRegisteredGeneration != generation)
    {
        // 世代をまたいで解除すると、同じUUIDが新しく登録した遮断まで外れるため、古い登録状態は捨てる。
        mRegisteredGeneration.reset();
    }
    if (mOwner->GetComponent<NavMeshObstacle>() != this)
    {
        return;
    }

    const BoxCollider* collider = mOwner->GetComponent<BoxCollider>();
    const bool shouldBlock = !mIsReleased && IsEnabled() && mOwner->IsActive() && !mOwner->IsDestroyed() &&
        (!collider || collider->IsEnabled());
    if (shouldBlock && !mRegisteredGeneration && navigation.HasObstaclePolygons(mOwner->GetUUID()))
    {
        navigation.SetObstacleBlocked(mOwner->GetUUID(), true);
        mRegisteredGeneration = generation;
    }
    else if (!shouldBlock && mRegisteredGeneration)
    {
        navigation.SetObstacleBlocked(mOwner->GetUUID(), false);
        mRegisteredGeneration.reset();
    }
}

void NavMeshObstacle::ReleaseBlock()
{
    mIsReleased = true;
    if (mRegisteredGeneration == NavigationSystem::GetInstance().GetNavMeshGeneration())
    {
        NavigationSystem::GetInstance().SetObstacleBlocked(mOwner->GetUUID(), false);
    }
    mRegisteredGeneration.reset();
}

NavigationObstacleVolume NavMeshObstacle::GetWorldVolume(float agentRadius) const
{
    if (!mTransform || mSize.x <= 0.0f || mSize.y <= 0.0f || mSize.z <= 0.0f)
    {
        return {};
    }

    // 親の変換を含む8頂点から範囲を作り、回転と非一様スケールによる傾きも床への投影に含める。
    const auto& world = mTransform->GetWorldMatrix();
    NavigationObstacleVolume volume;
    volume.ownerID = mOwner->GetUUID();
    std::array<Vector2, 8> points;
    for (std::size_t i = 0; i < points.size(); ++i)
    {
        const Vector3 local = mCenter + Vector3(
            (i & 1) ? mSize.x * 0.5f : -mSize.x * 0.5f,
            (i & 2) ? mSize.y * 0.5f : -mSize.y * 0.5f,
            (i & 4) ? mSize.z * 0.5f : -mSize.z * 0.5f);
        const Vector3 point = Vector3::Transform(local, world);
        if (!std::isfinite(point.x) || !std::isfinite(point.y) || !std::isfinite(point.z))
        {
            return {};
        }
        points[i] = { point.x, point.z };
        volume.minY = i == 0 ? point.y : (std::min)(volume.minY, point.y);
        volume.maxY = i == 0 ? point.y : (std::max)(volume.maxY, point.y);
    }

    const auto hull = BuildFootprint(points);
    if (hull.size() < 3 || volume.minY >= volume.maxY)
    {
        return {};
    }

    // 各辺をワールド単位で同じ距離だけ外へ移す。ローカル寸法に加えると拡大率によって余白が変わってしまう。
    const float padding = (std::max)(agentRadius, 0.0f) + mExtraPadding;
    volume.footprint.reserve(hull.size());
    for (std::size_t i = 0; i < hull.size(); ++i)
    {
        const auto& current = hull[i];
        const Vector2 incoming = current - hull[(i + hull.size() - 1) % hull.size()];
        const Vector2 outgoing = hull[(i + 1) % hull.size()] - current;
        Vector2 incomingNormal(incoming.y, -incoming.x);
        Vector2 outgoingNormal(outgoing.y, -outgoing.x);
        incomingNormal.Normalize();
        outgoingNormal.Normalize();
        // 単位法線の和を二等分線に使い、両辺から余白ぶん離れた交点を求める。
        // 極端に鋭い角では分母がゼロに近づくため、長い突起を避けて一方の辺の法線を使う。
        constexpr float CornerEpsilon = 0.0001f;
        const float denominator = 1.0f + incomingNormal.Dot(outgoingNormal);
        const Vector2 offset = denominator > CornerEpsilon
            ? (incomingNormal + outgoingNormal) * (padding / denominator)
            : outgoingNormal * padding;
        volume.footprint.push_back(current + offset);
    }
    return volume;
}

/** @brief 現在の設定でベイクされる範囲と、既にベイクされ実際に塞いでいる面を重ねて表示する */
void NavMeshObstacle::DrawDebug(Renderer*)
{
    float agentRadius = 0.0f;
    if (const Scene* scene = SceneManager::GetInstance().GetCurrentScene())
    {
        for (GameObject* object : scene->GetRawCurrentSceneGameObjects())
        {
            const auto* surface = object->GetComponent<NavMeshSurface>();
            if (surface && surface->IsEnabled() && object->IsActive())
            {
                agentRadius = surface->GetBuildSetting().agentRadius;
                break;
            }
        }
    }

    const auto volume = GetWorldVolume(agentRadius);
    const Vector3 volumeColor(1.0f, 1.0f, 0.0f);
    // 枠と同じ範囲を視界コーンと同程度の濃さで塗り、家具と床を透かして境界を確認できるようにする。
    DebugDraw::AddFilledPrism(volume.footprint, volume.minY, volume.maxY,
        DirectX::SimpleMath::Color(volumeColor.x, volumeColor.y, volumeColor.z, 0.2f));
    for (std::size_t i = 0; i < volume.footprint.size(); ++i)
    {
        const auto& a = volume.footprint[i];
        const auto& b = volume.footprint[(i + 1) % volume.footprint.size()];
        const Vector3 lower(a.x, volume.minY, a.y);
        const Vector3 upper(a.x, volume.maxY, a.y);
        DebugDraw::AddLine({ lower, upper, volumeColor });
        DebugDraw::AddLine({ lower, { b.x, volume.minY, b.y }, volumeColor });
        DebugDraw::AddLine({ upper, { b.x, volume.maxY, b.y }, volumeColor });
    }

    // 通常のNavMesh表示と深度が重ならないよう、遮断ポリゴンの輪郭を少し上に描く。
    std::vector<Vector3> edges;
    NavigationSystem::GetInstance().CollectBlockedObstacleEdges(mOwner->GetUUID(), edges);
    const Vector3 heightOffset(0.0f, 0.15f, 0.0f);
    const Vector3 blockedColor(1.0f, 0.25f, 0.05f);
    for (std::size_t i = 0; i < edges.size(); i += 2)
    {
        DebugDraw::AddLine({ edges[i] + heightOffset, edges[i + 1] + heightOffset, blockedColor });
    }
}

/** @brief 箱からの初期値取り込みと、Play・Pause中のコライダー連動検証をInspectorに表示する */
void NavMeshObstacle::DebugComponent()
{
    Component::DebugComponent();
    ImGui::PushID(this);
    auto* collider = mOwner->GetComponent<BoxCollider>();
    if (collider && ImGui::Button("Copy BoxCollider Bounds"))
    {
        mCenter = collider->GetCenter();
        mSize = collider->GetSize();
    }

    if (!NavigationSystem::GetInstance().HasObstaclePolygons(mOwner->GetUUID()))
    {
        ImGui::TextUnformatted("No baked obstacle polygons. Check the volume and build NavMesh.");
    }
    // Playスナップショットから復元できる間だけ、検証でシーンのコライダーを切り替える。
    if (SceneManager::GetInstance().GetEditorState() != EditorState::Edit)
    {
        if (!mIsReleased && ImGui::Button("Test Disable Collider and Release"))
        {
            if (collider) collider->SetEnabled(false);
            ReleaseBlock();
        }
        else if (mIsReleased && ImGui::Button("Test Restore Obstacle"))
        {
            if (collider) collider->SetEnabled(true);
            mIsReleased = false;
        }
    }
    RefreshBlock();
    ImGui::PopID();
}
