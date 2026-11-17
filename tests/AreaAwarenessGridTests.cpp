#include "AI/AreaAwarenessGridBuilder.h"
#include "AI/AreaAwarenessMap.h"
#include "Component/Enemy/EnemyAreaAwareness.h"
#include "Asset/AssetRegistry.h"
#include "ComponentFactory.h"
#include "GameObject.h"
#include "NavigationSystem.h"
#include "Physics/MathUtility.h"
#include "Renderer.h"
#include "SceneManager.h"
#include "SoundDataBase.h"
#include "Transform.h"
#include "EngineTestSupport.h"
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

using namespace DirectX::SimpleMath;

namespace
{
	// 検証用NavMeshの寸法。部屋の床を隙間で区切り、隙間を壁の代わりにする。
	// Recastは床の無い場所との境目からエージェントの半径(0.5)だけ削るため、0.2の隙間でも両側のNavMeshは1.2離れる。
	constexpr float WallGap = 0.2f;
	constexpr float RoomSize = 10.0f;
	constexpr float DoorMinZ = 4.0f;	//部屋Aと部屋Bの間の壁に開けたドアの範囲
	constexpr float DoorMaxZ = 6.0f;
	constexpr float TableHeight = 0.8f;	//乗り越えられる段差(0.4)より高く、エージェントの高さ(2.0)より低いため、天板の下の床は歩けなくなる
	constexpr float FixtureSpacing = 1.0f;

	const Vector3 RoomAStart(2.0f, 0.0f, 2.0f);
	const Vector3 RoomBCenter(16.0f, 0.0f, 5.0f);
	const Vector3 RoomCCenter(5.0f, 0.0f, 16.0f);

	// AlphaSceneの敵の初期位置とノード間隔。ステージは5倍に拡大されている。
	const Vector3 AlphaEnemyPosition(78.8356f, -10.0f, 157.6173f);
	constexpr float AlphaSpacing = 5.0f;

	/**
	 * @brief 三角形を2枚並べた水平な四角形を、NavMeshの入力形状へ追加する
	 * @param minimum X・Zの最小側の角
	 * @param maximum X・Zの最大側の角
	 * @param height 面の高さ
	 * @param vertices 頂点の追加先
	 * @param indices インデックスの追加先
	 */
	void AppendNavQuad(const Vector2& minimum, const Vector2& maximum, float height, std::vector<float>& vertices, std::vector<int>& indices)
	{
		const int first = static_cast<int>(vertices.size() / 3);
		const float corners[4][2] = { { minimum.x, minimum.y }, { minimum.x, maximum.y }, { maximum.x, maximum.y }, { maximum.x, minimum.y } };
		for (const auto& corner : corners)
		{
			vertices.insert(vertices.end(), { corner[0], height, corner[1] });
		}
		// Recastは上向きの面だけを歩行可能とするため、上から見て法線が+Yになる順に並べる。
		indices.insert(indices.end(), { first, first + 1, first + 2, first, first + 2, first + 3 });
	}

	/**
	 * @brief 3つの部屋と机を持つNavMeshを作る
	 *
	 * 部屋A(左手前)と部屋B(右手前)は薄い壁で区切り、壁にドアを1つ開ける。
	 * 部屋C(左奥)は部屋Aと薄い壁で区切るだけでドアを開けず、どこからも歩いて行けない。
	 * 部屋Aの机の天板は床とつながらない小島になる。
	 */
	void BuildFixtureNavigation()
	{
		std::vector<float> vertices;
		std::vector<int> indices;
		const float roomBMinX = RoomSize + WallGap;
		const float roomCMinZ = RoomSize + WallGap;
		AppendNavQuad(Vector2(0.0f, 0.0f), Vector2(RoomSize, RoomSize), 0.0f, vertices, indices);
		AppendNavQuad(Vector2(roomBMinX, 0.0f), Vector2(roomBMinX + RoomSize, RoomSize), 0.0f, vertices, indices);
		AppendNavQuad(Vector2(0.0f, roomCMinZ), Vector2(RoomSize, roomCMinZ + RoomSize), 0.0f, vertices, indices);
		// ドアは壁の隙間を埋める床として作る。削られた後のNavMeshの幅は1.0になり、ノードの間隔と同じ細さになる。
		AppendNavQuad(Vector2(RoomSize, DoorMinZ), Vector2(roomBMinX, DoorMaxZ), 0.0f, vertices, indices);
		AppendNavQuad(Vector2(2.0f, 6.0f), Vector2(6.0f, 9.0f), TableHeight, vertices, indices);

		NavigationBuildSetting settings{};
		settings.cellSize = 0.1f;
		settings.cellHeight = 0.1f;
		Require(NavigationSystem::GetInstance().Build(vertices, indices, settings), "Fixture navigation must build");
	}

	/**
	 * @brief 指定座標から最も近いノードまでの距離を求める
	 * @param map 探すグリッド
	 * @param position 基準座標
	 * @return 最も近いノードまでの距離
	 */
	float DistanceToNearestNode(const AreaAwarenessMap& map, const Vector3& position)
	{
		const int index = map.FindNearestNode(position);
		Require(index >= 0, "Grid must have nodes");
		return Vector3::Distance(map.GetNodes()[index].position, position);
	}

	/** @brief 手作りのノードで、隣接の登録と最寄りノードの検索を確かめる */
	void TestMapBasics()
	{
		AreaAwarenessMap map;
		for (int index = 0; index < 4; ++index)
		{
			map.AddNode(Vector3(static_cast<float>(index), 0.0f, 0.0f));
		}
		map.AddEdge(0, 1, false);
		map.AddEdge(1, 2, true);
		// 同じノード同士や範囲外の番号は、隣接として登録されない。
		map.AddEdge(2, 2, false);
		map.AddEdge(0, 9, false);
		Require(map.GetEdgeCount() == 2, "Invalid edges must be ignored");
		Require(map.GetNeighbors(1).size() == 2, "An edge must be registered on both nodes");
		Require(map.GetNeighbors(2)[0].nodeIndex == 1 && map.GetNeighbors(2)[0].isDiagonal, "Neighbor must keep the diagonal flag");
		Require(map.GetNeighbors(3).empty(), "A node without edges must have no neighbors");

		Require(map.FindNearestNode(Vector3(2.8f, 0.0f, 0.4f)) == 3, "Nearest node must be found");
		map.Clear();
		Require(map.FindNearestNode(Vector3::Zero) == -1, "Empty map must have no nearest node");
	}

	/** @brief 壁越しの2点は短い経路で移動できず、ドアを通る長い経路なら移動できることを確かめる */
	void TestWalkableWithin()
	{
		BuildFixtureNavigation();
		const NavigationSystem& navigation = NavigationSystem::GetInstance();
		const Vector3 nearWallA(9.4f, 0.0f, 1.0f);
		const Vector3 nearWallB(10.8f, 0.0f, 1.0f);

		Require(navigation.IsStraightWalkable(Vector3(2.0f, 0.0f, 2.0f), Vector3(3.0f, 0.0f, 3.0f)), "Points in the same room must be straight walkable");
		Require(!navigation.IsStraightWalkable(nearWallA, nearWallB), "Points across a wall must not be straight walkable");
		Require(!navigation.IsWalkableWithin(nearWallA, nearWallB, 3.0f), "Points across a wall must need a long detour");
		Require(navigation.IsWalkableWithin(nearWallA, nearWallB, 12.0f), "Points across a wall must be connected through the door");
		Require(!navigation.IsWalkableWithin(RoomAStart, RoomCCenter, 100.0f), "Room C must not be reachable from room A");
	}

	/** @brief 検証用NavMeshでグリッドを作り、ドア・壁・机の扱いを確かめる */
	void TestGridOnFixture()
	{
		BuildFixtureNavigation();

		AreaAwarenessMap map;
		Require(AreaAwarenessGridBuilder::Build(FixtureSpacing, RoomAStart, map) == AreaGridState::Built, "Fixture grid must build");

		Require(DistanceToNearestNode(map, RoomBCenter) < FixtureSpacing, "Room B must be reached through the narrow door");

		bool hasDiagonalEdge = false;
		for (const AreaAwarenessMap::Node& node : map.GetNodes())
		{
			Require(node.position.z < RoomSize, "Room C behind a wall without a door must have no nodes");
			Require(node.position.y < TableHeight * 0.5f, "The table top must have no nodes");
		}

		const float wallX = RoomSize + WallGap * 0.5f;
		for (const AreaAwarenessMap::Edge& edge : map.GetEdges())
		{
			hasDiagonalEdge = hasDiagonalEdge || edge.isDiagonal;
			const Vector3& a = map.GetNodes()[edge.nodeA].position;
			const Vector3& b = map.GetNodes()[edge.nodeB].position;

			// 部屋Aと部屋Bの間の壁をまたぐ隣接線は、ドアのそばにしか無いはず。
			const bool crossesWall = (a.x < wallX) != (b.x < wallX);
			if (crossesWall)
			{
				const bool isNearDoor = a.z > DoorMinZ - FixtureSpacing && a.z < DoorMaxZ + FixtureSpacing
					&& b.z > DoorMinZ - FixtureSpacing && b.z < DoorMaxZ + FixtureSpacing;
				Require(isNearDoor, "Edges across the wall must pass through the door");
			}
		}
		Require(hasDiagonalEdge, "Grid must contain diagonal edges");

		// 部屋Cから広げると、ドアが無いため部屋Cの中だけにノードが置かれる。
		AreaAwarenessMap roomCMap;
		Require(AreaAwarenessGridBuilder::Build(FixtureSpacing, RoomCCenter, roomCMap) == AreaGridState::Built, "Room C grid must build");
		for (const AreaAwarenessMap::Node& node : roomCMap.GetNodes())
		{
			Require(node.position.z > RoomSize, "A grid started in room C must stay in room C");
		}

		// 開始位置の近くにNavMeshが無い場合は、どこから広げるか決められずノードを置かない。
		AreaAwarenessMap outsideMap;
		Require(AreaAwarenessGridBuilder::Build(FixtureSpacing, Vector3(50.0f, 0.0f, 50.0f), outsideMap) == AreaGridState::NoNodes, "Start far from the NavMesh must give no nodes");

		std::cout << "Fixture grid: " << map.GetNodeCount() << " nodes, " << map.GetEdgeCount() << " edges; room C grid: "
			<< roomCMap.GetNodeCount() << " nodes\n";
	}

	/** @brief Componentが、NavMeshの差し替え・間隔の変更・敵の移動に追従して作り直すことを確かめる */
	void TestComponentRefresh(Scene* scene)
	{
		BuildFixtureNavigation();

		GameObject* enemy = GameObject::Instantiate("Enemy");
		enemy->GetTransform()->SetLocalPosition(RoomAStart);
		auto* awareness = enemy->AddComponent<EnemyAreaAwareness>();
		awareness->LoadComponent({ { "NodeSpacing", FixtureSpacing } });
		scene->StartEditor();
		awareness->UpdateEditor(0.0f);

		Require(awareness->GetGridState() == AreaGridState::Built, "Component must build the grid in Edit mode");
		const int fineNodeCount = awareness->GetMap().GetNodeCount();
		Require(DistanceToNearestNode(awareness->GetMap(), RoomBCenter) < FixtureSpacing, "Component grid must reach room B");

		// Inspectorで間隔を広げた場合は、次の更新で粗いグリッドに作り直される。
		awareness->LoadComponent({ { "NodeSpacing", 2.0f } });
		awareness->UpdateEditor(0.0f);
		Require(awareness->GetMap().GetNodeCount() < fineNodeCount, "Changing Node Spacing must rebuild the grid");

		// 範囲外の間隔はInspectorの下限まで引き上げてから構築する。
		awareness->LoadComponent({ { "NodeSpacing", 0.01f } });
		awareness->UpdateEditor(0.0f);
		Require(awareness->GetMap().GetNodeCount() == fineNodeCount, "Too small spacing must be clamped to the minimum");

		// 同じ部屋の中で動かしただけでは作り直さず、ノードの並びは変わらない。
		const Vector3 firstNode = awareness->GetMap().GetNodes()[0].position;
		enemy->GetTransform()->SetLocalPosition(Vector3(4.0f, 0.0f, 3.0f));
		awareness->UpdateEditor(0.0f);
		Require(Vector3::DistanceSquared(awareness->GetMap().GetNodes()[0].position, firstNode) <= MathUtility::ZeroEpsilon, "Moving inside the same room must not rebuild the grid");

		// NavMeshを破棄するとグリッドも消え、焼き直すと世代番号が変わって作り直される。
		const unsigned int generation = NavigationSystem::GetInstance().GetNavMeshGeneration();
		NavigationSystem::GetInstance().Clear();
		awareness->UpdateEditor(0.0f);
		Require(awareness->GetGridState() == AreaGridState::NavMeshNotReady && awareness->GetMap().GetNodeCount() == 0,
			"Grid must be cleared when the NavMesh is removed");
		BuildFixtureNavigation();
		Require(NavigationSystem::GetInstance().GetNavMeshGeneration() != generation, "Rebuilding the NavMesh must change its generation");
		awareness->UpdateEditor(0.0f);
		Require(awareness->GetGridState() == AreaGridState::Built && awareness->GetMap().GetNodeCount() == fineNodeCount,
			"Grid must be rebuilt after the NavMesh is rebuilt");

		// 敵をドアの無い部屋Cへ動かすと、部屋Cから広げ直したグリッドになる。
		enemy->GetTransform()->SetLocalPosition(RoomCCenter);
		awareness->UpdateEditor(0.0f);
		Require(DistanceToNearestNode(awareness->GetMap(), RoomCCenter) < FixtureSpacing, "Grid must follow the enemy into room C");
		Require(DistanceToNearestNode(awareness->GetMap(), RoomAStart) > RoomSize * 0.5f, "Room A must leave the grid after the enemy moves to room C");

		enemy->Destroy();
	}

	/**
	 * @brief AlphaSceneのNavMeshでグリッドを作り、規模と構築時間を表示して、確認用にノードと隣接線を書き出す
	 * @param outputDir 書き出し先のフォルダー
	 */
	void ReportAlphaSceneGrid(const std::filesystem::path& outputDir)
	{
		Require(NavigationSystem::GetInstance().LoadNavMesh("assets/NavMesh/Alpha_Kitchen_v13.navmesh"), "AlphaScene NavMesh must load");

		AreaAwarenessMap map;
		const auto start = std::chrono::steady_clock::now();
		const AreaGridState state = AreaAwarenessGridBuilder::Build(AlphaSpacing, AlphaEnemyPosition, map);
		const auto end = std::chrono::steady_clock::now();
		Require(state == AreaGridState::Built, "AlphaScene grid must build without reaching the node limit");

		const double milliseconds = std::chrono::duration<double, std::milli>(end - start).count();
		std::cout << "AlphaScene grid (spacing " << AlphaSpacing << "): " << map.GetNodeCount() << " nodes, "
			<< map.GetEdgeCount() << " edges, built in " << milliseconds << " ms\n";

		std::filesystem::create_directories(outputDir);
		std::ofstream file(outputDir / "alpha_grid.txt");
		for (const AreaAwarenessMap::Node& node : map.GetNodes())
		{
			file << "N " << node.position.x << ' ' << node.position.z << '\n';
		}
		for (const AreaAwarenessMap::Edge& edge : map.GetEdges())
		{
			file << "E " << edge.nodeA << ' ' << edge.nodeB << ' ' << edge.isDiagonal << '\n';
		}
		file << "S " << AlphaEnemyPosition.x << ' ' << AlphaEnemyPosition.z << '\n';
	}
}

int main()
{
	const auto projectDir = std::filesystem::current_path();
	auto& manager = SceneManager::GetInstance();
	try
	{
		Require(SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)), "COM initialization");
		Require(SUCCEEDED(Renderer::InitDevice()), "D3D initialization failed");
		ComponentFactory::RegisterComponents();
		AssetRegistry::GetInstance().Init(projectDir / "assets");
		SoundDataBase::GetInstance().Init(projectDir / "assets/Sound/SoundDatabase.json");

		const auto outputDir = projectDir.parent_path() / "x64/AreaAwarenessGridTests";
		TestMapBasics();
		TestWalkableWithin();
		TestGridOnFixture();
		Scene* scene = OpenEmptyScene(projectDir, outputDir / "fixture", SceneName::Title);
		TestComponentRefresh(scene);
		ReportAlphaSceneGrid(outputDir);

		manager.Uninit();
		std::cout << "PASS: map edges, walkable-within checks, grid through a narrow door without crossing walls or table tops, "
			"rebuild on spacing/NavMesh changes and when the enemy leaves the grid, AlphaScene grid\n";
		std::cout.flush();
		std::_Exit(0);
	}
	catch (const std::exception& error)
	{
		std::filesystem::current_path(projectDir);
		std::cerr << "FAIL: " << error.what() << '\n';
		std::cerr.flush();
		// シーンを残したまま静的オブジェクトの破棄へ進むとプロセスが終了しない場合があるため、ここで終える。
		std::_Exit(1);
	}
}
