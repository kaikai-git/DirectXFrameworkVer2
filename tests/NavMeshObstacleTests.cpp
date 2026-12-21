#include "Asset/AssetRegistry.h"
#include "BoxCollider.h"
#include "ComponentFactory.h"
#include "GameObject.h"
#include "NavMeshAgent.h"
#include "NavMeshObstacle.h"
#include "NavMeshSurface.h"
#include "NavigationSystem.h"
#include "Renderer.h"
#include "SceneManager.h"
#include "SoundDataBase.h"
#include "TestSupport.h"
#include "Transform.h"
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include "RuntimeTestSupport.h"

using DirectX::SimpleMath::Vector2;
using DirectX::SimpleMath::Vector3;

namespace
{
    /**
     * @brief 同じ平面位置に階を重ね、机と椅子が下階の一部だけを共有するテスト用メッシュを作って検証する
     * @param outputDir 保存・再読込の検証に使う一時出力フォルダー
     */
    void TestOverlapAndFloors(const std::filesystem::path& outputDir)
    {
        const std::vector<float> vertices{
            -12, 0, -10, -12, 0, 10, 12, 0, 10, 12, 0, -10,
            -12, 8, -10, -12, 8, 10, 12, 8, 10, 12, 8, -10
        };
        const std::vector<int> indices{ 0, 1, 2, 0, 2, 3, 4, 5, 6, 4, 6, 7 };
        const std::vector<NavigationObstacleVolume> obstacles{
            { "Table", { {-4, -3}, {2, -3}, {2, 3}, {-4, 3} }, -0.1f, 2.0f },
            { "Chair", { {-1, -2}, {5, -2}, {5, 4}, {-1, 4} }, -0.1f, 2.0f }
        };
        NavigationBuildSetting settings;
        settings.cellSize = 0.25f;
        const Vector3 start(-9.0f, 0.0f, 0.0f);
        const Vector3 end(9.0f, 0.0f, 0.0f);
        NavigationSystem& navigation = NavigationSystem::GetInstance();
        Require(navigation.Build(vertices, indices, settings, {}, obstacles), "Overlapping fixture must bake");
        Require(navigation.HasObstaclePolygons("Table") && navigation.HasObstaclePolygons("Chair"), "Both pieces of furniture must have baked polygons");
        navigation.SetObstacleBlocked("Table", true);
        navigation.SetObstacleBlocked("Chair", true);
        std::vector<Vector3> path;
        Require(navigation.FindPath(start, end, path) && path.size() > 2, "Route must go around the furniture");
        Require(!navigation.IsStraightWalkable(start, end), "Detour ray must reject the blocked crossing");
        Require(navigation.IsStraightWalkable(start + Vector3(0, 0, -6), end + Vector3(0, 0, -6)), "The wide side aisle must stay open");
        Require(navigation.IsStraightWalkable(start + Vector3(0, 8, 0), end + Vector3(0, 8, 0)), "The upper floor must stay open");

        const std::string filePath = (outputDir / "Overlap.navmesh").string();
        Require(navigation.SaveNavMesh(filePath), "Active obstacles must be saveable");
        navigation.SetObstacleBlocked("Table", false);
        navigation.SetObstacleBlocked("Table", false);
        Vector3 nearest;
        const Vector3 smallSearch(0.25f, 1.0f, 0.25f);
        Require(navigation.FindNearestPointWithinExtents({ -3, 0, 0 }, smallSearch, nearest), "The table-only surface must reopen");
        Require(!navigation.FindNearestPointWithinExtents({ 0, 0, 0 }, smallSearch, nearest), "The shared surface must stay blocked by the chair");
        navigation.SetObstacleBlocked("Chair", false);
        Require(navigation.IsStraightWalkable(start, end), "The direct route must reopen after both releases");

        Require(navigation.LoadNavMesh(filePath), "Saved obstacle coverage must load");
        Require(navigation.IsStraightWalkable(start, end), "Saved runtime flags must not block a route before registration");
        navigation.SetObstacleBlocked("Table", true);
        navigation.SetObstacleBlocked("Chair", true);
        Require(navigation.FindPath(start, end, path) && path.size() > 2, "Restored coverage must make the same route detour");
        Require(navigation.Build(vertices, indices, settings), "A bake without furniture must succeed");
        Require(!navigation.HasObstaclePolygons("Table") && navigation.IsStraightWalkable(start, end),
            "A new bake must discard the old polygon references and blockage counts");
    }

    /** @brief 回転・非一様スケールを掛けても、各辺に同じワールド単位の余白が付くことを確かめる */
    void TestWorldPadding()
    {
        GameObject furniture;
        furniture.GetTransform()->SetLocalPosition(10.0f, 5.0f, -9.0f);
        furniture.GetTransform()->SetLocalScale(4.0f, 3.0f, 2.0f);
        furniture.GetTransform()->SetLocalRotation(0.0f, 30.0f, 0.0f);
        NavMeshObstacle* obstacle = furniture.AddComponent<NavMeshObstacle>();
        const NavigationObstacleVolume unpadded = obstacle->GetWorldVolume(0.0f);
        obstacle->LoadComponent({ {"ExtraPadding", 0.5f} });
        const NavigationObstacleVolume padded = obstacle->GetWorldVolume(2.0f);
        Require(unpadded.footprint.size() == 4 && padded.footprint.size() == 4, "A yaw-rotated box must keep four footprint corners");
        Require(std::abs(padded.minY - 5.0f) < 0.001f && std::abs(padded.maxY - 8.0f) < 0.001f, "Padding must not change vertical bounds");
        for (std::size_t i = 0; i < unpadded.footprint.size(); ++i)
        {
            const Vector2 side = unpadded.footprint[(i + 1) % unpadded.footprint.size()] - unpadded.footprint[i];
            const Vector2 outward(side.y, -side.x);
            // 法線方向の成分だけを比べ、角の斜め方向の伸びを辺の余白に含めない。
            const float padding = (padded.footprint[i] - unpadded.footprint[i]).Dot(outward) / outward.Length();
            Require(std::abs(padding - 2.5f) < 0.001f, "Every world-space edge must include AgentRadius and ExtraPadding");
        }
    }

    /**
     * @brief AlphaSceneの実物をベイクし、机を解除した前後とシーン再読込で同じ経路を調べる
     * @param outputDir 本番アセットを上書きせずにベイク結果を保存するフォルダー
     */
    void TestAlphaKitchen(const std::filesystem::path& outputDir)
    {
        SceneManager& manager = SceneManager::GetInstance();
        manager.RequestChangeScene(SceneName::AlphaScene);
        manager.ApplyPendingChanges();
        Scene* scene = manager.GetCurrentScene();
        Require(scene != nullptr, "AlphaScene must load");
        GameObject* table = scene->FindGameObject("Table");
        NavMeshObstacle* obstacle = table ? table->GetComponent<NavMeshObstacle>() : nullptr;
        BoxCollider* collider = table ? table->GetComponent<BoxCollider>() : nullptr;
        GameObject* house = scene->FindGameObject("HouseBody");
        NavMeshSurface* surface = house ? house->GetComponent<NavMeshSurface>() : nullptr;
        Require(obstacle && collider && surface, "AlphaScene must contain the configured kitchen table and surface");
        GameObject* bottle = scene->FindGameObject("Bottle_02");
        Require(bottle != nullptr, "AlphaScene must contain a pickup on the table");
        scene->StartEditor();
        scene->UpdateEditor(0.0f);

        // ベイクで台所以外の巡回範囲が消えていないか、従来の保存データで行けた地点を基準にする。
        NavigationSystem& navigation = NavigationSystem::GetInstance();
        Require(navigation.LoadNavMesh("assets/NavMesh/Alpha_Kitchen_v13.navmesh"), "Legacy navmesh must load");
        const Vector3 enemyStart = scene->FindGameObject("Enemy")->GetTransform()->GetWorldPosition();
        std::vector<Vector3> priorPatrolDestinations;
        std::vector<Vector3> path;
        for (const char* name : { "PatrolPoint1", "PatrolPoint2", "PatrolPoint3", "PatrolPoint4" })
        {
            const Vector3 position = scene->FindGameObject(name)->GetTransform()->GetWorldPosition();
            if (navigation.FindPath(enemyStart, position, path))
            {
                priorPatrolDestinations.push_back(position);
            }
        }
        Require(!priorPatrolDestinations.empty(), "Legacy navmesh must have reachable patrol points");

        const std::string bakePath = (outputDir / "Alpha_Kitchen.navmesh").string();
        surface->LoadComponent({ {"NavMeshFilePath", bakePath} });
        Require(surface->Build(), "AlphaScene with the kitchen obstacle must bake and save");

        const std::string tableID = table->GetUUID();
        Require(navigation.HasObstaclePolygons(tableID), "Kitchen table must have baked polygons");
        std::vector<Vector3> blockedEdges;
        navigation.CollectBlockedObstacleEdges(tableID, blockedEdges);
        Require(!blockedEdges.empty() && collider->IsEnabled(), "The table must start with blocking polygons and collider enabled");
        for (const Vector3& position : priorPatrolDestinations)
        {
            Require(navigation.FindPath(enemyStart, position, path), "The rebake must preserve existing patrol routes outside the kitchen");
        }

        // 机の中心をZ方向に横切る同じ位置から、遮断中は脇道、解除後は直進になることを確認する。
        const Vector3 start(71.691f, -9.948158f, 128.981f);
        const Vector3 end(71.691f, -9.948158f, 160.981f);
        Require(!navigation.IsStraightWalkable(start, end) && navigation.FindPath(start, end, path) && path.size() > 2,
            "The intact table must force a detour");
        // 机の中央を横切る経路だけでは、卓上のビンが床に残した局所的な穴を検出できない。
        const Vector3 bottlePosition = bottle->GetTransform()->GetWorldPosition();
        const Vector3 belowBottle(bottlePosition.x, start.y, bottlePosition.z);
        const auto hasFloorBelowBottle = [&navigation, &belowBottle]()
        {
            Vector3 nearest;
            // 最寄りの穴の縁へ補正されただけの場合を除き、真下の座標に歩行面があることを確かめる。
            return navigation.FindNearestPointWithinExtents(belowBottle, { 0.1f, 0.5f, 0.1f }, nearest) &&
                std::abs(nearest.x - belowBottle.x) <= 0.01f && std::abs(nearest.z - belowBottle.z) <= 0.01f;
        };
        Require(!hasFloorBelowBottle(), "The intact table must block the exact point below the pickup");
        GameObject agentOwner;
        agentOwner.GetTransform()->SetWorldPosition(start);
        NavMeshAgent* agent = agentOwner.AddComponent<NavMeshAgent>();
        Require(agent->SetDestination(end), "The agent must accept the detour before the table is released");

        const unsigned int generation = navigation.GetNavMeshGeneration();
        collider->SetEnabled(false);
        obstacle->ReleaseBlock();
        obstacle->ReleaseBlock();
        Require(!collider->IsEnabled() && generation == navigation.GetNavMeshGeneration(), "Release must keep the same mesh");
        Require(navigation.IsStraightWalkable(start, end) && navigation.FindPath(start, end, path) && path.size() == 2,
            "Replanning after release must cross the old footprint directly");
        Require(hasFloorBelowBottle(),
            "The floor directly below the tabletop pickup must reopen without snapping to a hole edge");
        Require(navigation.IsStraightWalkable({ belowBottle.x, start.y, start.z }, { belowBottle.x, end.y, end.z }),
            "A straight route through the old hole must be traversable");
        StepRuntime(agent, 0.5f);
        Require(agent->GetMoveDirection().z > 0.99f, "The agent must replan toward its original destination when the route opens");

        surface->StartRuntime();
        Require(navigation.IsStraightWalkable(start, end), "Starting runtime must not re-register a released table");

        manager.RequestChangeScene(SceneName::AlphaScene);
        manager.ApplyPendingChanges();
        scene = manager.GetCurrentScene();
        scene->StartEditor();
        Require(navigation.HasObstaclePolygons(tableID) && !navigation.IsStraightWalkable(start, end) &&
            navigation.FindPath(start, end, path) && path.size() > 2, "Reloading the shipped Alpha scene must restore the detour");
        table = scene->FindGameObject("Table");
        table->GetComponent<BoxCollider>()->SetEnabled(false);
        table->GetComponent<NavMeshObstacle>()->ReleaseBlock();
        Require(hasFloorBelowBottle(), "The released floor below the pickup must survive saving and reloading");
    }
}

int main()
{
    SceneManager& manager = SceneManager::GetInstance();
    try
    {
        const std::filesystem::path projectDir = std::filesystem::current_path();
        const std::filesystem::path outputDir = projectDir.parent_path() / "x64/NavMeshObstacleTests";
        Require(SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)), "COM initialization");
        Require(SUCCEEDED(Renderer::InitDevice()), "D3D initialization");
        ComponentFactory::RegisterComponents();
        AssetRegistry::GetInstance().Init(projectDir / "assets");
        SoundDataBase::GetInstance().Init(projectDir / "assets/Sound/SoundDatabase.json");

        TestWorldPadding();
        TestOverlapAndFloors(outputDir);
        TestAlphaKitchen(outputDir);
        manager.Uninit();
        std::cout << "PASS: world padding, overlapping furniture and upper floor, AlphaScene detour and crossing, floor below tabletop pickup, saved mesh reload\n";
        std::cout.flush();
        std::_Exit(0);
    }
    catch (const std::exception& error)
    {
        manager.Uninit();
        std::cerr << "FAIL: " << error.what() << std::endl;
        std::_Exit(1);
    }
}
