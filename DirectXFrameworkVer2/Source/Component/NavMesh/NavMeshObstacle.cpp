#include "NavMeshObstacle.h"
#include "BoxCollider.h"
#include "SceneManager.h"
#include "DebugDraw.h"
#include "GameObject.h"
#include "NavigationSystem.h"
#include "Transform.h"
#include "Physics/MathUtility.h"
#include "Physics/PolygonMath.h"
#include <algorithm>
#include <array>
#include <imgui.h>

using DirectX::SimpleMath::Vector2;
using DirectX::SimpleMath::Vector3;

/**
 * @brief 障害物ごとに調整できるベイク範囲をInspectorとシーン保存へ登録する
 * @param owner 固定障害物のGameObject
 * @param updateOrder コンポーネントの更新順序
 */
NavMeshObstacle::NavMeshObstacle(GameObject* owner, int updateOrder)
    : Component(owner, updateOrder)
{
    RegisterVector3Property("Center", "中心のずれ", mCenter);
    RegisterVector3Property("Size", "サイズ (X幅・Y高さ・Z奥行き)", mSize, 0.1f, 0.001f, 100000.0f);
    RegisterFloatProperty("ExtraPadding", "追加の余白 (ワールド)", mExtraPadding, 0.05f, 0.0f, 100000.0f);
}

/** @brief 障害物そのものが破棄された場合も、その障害物の遮断だけを解除する */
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

void NavMeshObstacle::UpdateRuntime()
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
    NavigationSystem& navigation = NavigationSystem::GetInstance();
    const unsigned int generation = navigation.GetNavMeshGeneration();

    //登録済みの世代番号が存在し、なおかつ現在の世代番号と異なっているか
    if (mRegisteredGeneration && *mRegisteredGeneration != generation)
    {
        // 世代をまたいで解除すると、同じUUIDが新しく登録した遮断まで外れるため、古い登録状態は捨てる。
        mRegisteredGeneration.reset();
    }

    //同一のインスタンスか確認
    if (mOwner->GetComponent<NavMeshObstacle>() != this)
    {
        return;
    }

    const BoxCollider* collider = mOwner->GetComponent<BoxCollider>();

    //遮断する必要があるか判定
    const bool shouldBlock = !mIsReleased && IsEnabled() && mOwner->IsActive() && !mOwner->IsDestroyed() &&
        (!collider || collider->IsEnabled());
    if (shouldBlock && !mRegisteredGeneration && navigation.HasObstaclePolygons(mOwner->GetUUID()))
    {
        //NavMeshの遮断を登録する
        navigation.SetObstacleBlocked(mOwner->GetUUID(), true);
        mRegisteredGeneration = generation;
    }
   //遮 断する必要がなくなったにもかかわらず、まだ遮断登録されている場合に、遮断を解除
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
    std::array<Vector3, 8> corners;
    MathUtility::TransformBoxCorners(mCenter, mSize * 0.5f, mTransform->GetWorldMatrix(), corners);

    // 壊れた行列から作った範囲でNavMesh全体の焼きを狂わせないよう、1頂点でも有限でなければ範囲を作らない。
    std::array<Vector2, 8> points;
    for (std::size_t i = 0; i < corners.size(); ++i)
    {
        if (!MathUtility::IsFinite(corners[i]))
        {
            return {};
        }
        points[i] = { corners[i].x, corners[i].z };
    }

    NavigationObstacleVolume volume;
    volume.ownerID = mOwner->GetUUID();

    //箱全体の高さの範囲を求める
    const auto [lowest, highest] = std::minmax_element(corners.begin(), corners.end(),
        [](const Vector3& a, const Vector3& b)
        {
            return a.y < b.y;
        });
    volume.minY = lowest->y;
    volume.maxY = highest->y;

    //凸包を作成する
    const std::vector<Vector2> hull = PolygonMath::BuildConvexHull(points);
    if (hull.size() < 3 || volume.minY >= volume.maxY)
    {
        return {};
    }

    // 各辺をワールド単位で同じ距離だけ外へ移す。ローカル寸法に加えると拡大率によって余白が変わってしまう。
    const float padding = (std::max)(agentRadius, 0.0f) + mExtraPadding;
    volume.footprint = PolygonMath::OffsetConvexPolygon(hull, padding);
    return volume;
}

/**
 * @brief 今の箱の位置と大きさで焼いた場合の範囲と、既にベイクされ実際に塞いでいる面を重ねて表示する
 * 範囲を広げる半径には焼き済みNavMeshの値を使う。NavMeshSurfaceのAgentRadiusを変えた場合、焼き直すまで表示に反映されない。
 */
void NavMeshObstacle::DrawDebug(Renderer*)
{
    // 焼くときと同じ半径で広げないと、表示が実際に塞がる範囲より敵の半径ぶん小さくなる。
    const float agentRadius = NavigationSystem::GetInstance().GetBakedAgentRadius();
    const NavigationObstacleVolume volume = GetWorldVolume(agentRadius);
    const Vector3 volumeColor(1.0f, 1.0f, 0.0f);
    // 枠と同じ範囲を視界コーンと同程度の濃さで塗り、障害物と床を透かして境界を確認できるようにする。
    DebugDraw::AddFilledPrism(volume.footprint, volume.minY, volume.maxY,
        DirectX::SimpleMath::Color(volumeColor.x, volumeColor.y, volumeColor.z, 0.2f));
    for (std::size_t i = 0; i < volume.footprint.size(); ++i)
    {
        const Vector2& a = volume.footprint[i];
        const Vector2& b = volume.footprint[(i + 1) % volume.footprint.size()];
        const Vector3 lower(a.x, volume.minY, a.y);
        const Vector3 upper(a.x, volume.maxY, a.y);

        //ボリュームの淵の線を描画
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
    BoxCollider* collider = mOwner->GetComponent<BoxCollider>();
    if (collider && ImGui::Button("BoxColliderの範囲をコピー"))
    {
        mCenter = collider->GetCenter();
        mSize = collider->GetSize();
    }

    //このGameObjectのUUIDに対応する障害物ポリゴンが、NavMeshに存在するか確認
    if (!NavigationSystem::GetInstance().HasObstaclePolygons(mOwner->GetUUID()))
    {
        ImGui::TextUnformatted("焼き込まれた障害物のポリゴンがありません。範囲を確かめてNavMeshを作り直してください。");
    }
    // Playスナップショットから復元できる間だけ、検証でシーンのコライダーを切り替える。
    if (SceneManager::GetInstance().GetEditorState() != EditorState::Edit)
    {
        if (!mIsReleased && ImGui::Button("当たり判定を消して障害物を外す (テスト)"))
        {
            if (collider) collider->SetEnabled(false);
            ReleaseBlock();
        }
        else if (mIsReleased && ImGui::Button("障害物を戻す (テスト)"))
        {
            if (collider) collider->SetEnabled(true);
            mIsReleased = false;
        }
    }
    RefreshBlock();
    ImGui::PopID();
}
