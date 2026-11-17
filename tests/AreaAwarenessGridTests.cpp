#include "AI/AreaAwarenessGridBuilder.h"
#include "AI/AreaAwarenessMap.h"
#include "Component/Enemy/EnemyAreaAwareness.h"
#include "Component/Enemy/EnemyVision.h"
#include "Asset/AssetRegistry.h"
#include "BoxCollider.h"
#include "ComponentFactory.h"
#include "GameObject.h"
#include "NavigationSystem.h"
#include "Physics/MathUtility.h"
#include "Renderer.h"
#include "SceneManager.h"
#include "SoundDataBase.h"
#include "System/Debug/EnemyPerceptionDebugSettings.h"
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

	/**
	 * @brief 指定座標に最も近いノードの未確認度を求める
	 * @param map 探すグリッド
	 * @param position 基準座標
	 * @return 最も近いノードの未確認度
	 */
	float UnseenNear(const AreaAwarenessMap& map, const Vector3& position)
	{
		const int index = map.FindNearestNode(position);
		Require(index >= 0, "Grid must have nodes");
		return map.GetNodes()[index].unseen;
	}

	/**
	 * @brief 未確認度が0（今見えている）のノードを数える
	 * @param map 数えるグリッド
	 * @return 未確認度が0のノードの数
	 */
	int CountSeenNodes(const AreaAwarenessMap& map)
	{
		int count = 0;
		for (const AreaAwarenessMap::Node& node : map.GetNodes())
		{
			if (node.unseen <= MathUtility::ZeroEpsilon)
			{
				++count;
			}
		}
		return count;
	}

	/** @brief 未確認度の初期値・増加・上限・見たときのリセットを、手作りのノードで確かめる */
	void TestUnseenValues()
	{
		AreaAwarenessMap map;
		map.AddNode(Vector3::Zero);
		map.AddNode(Vector3::UnitX);
		Require(map.GetNodes()[0].unseen == 1.0f, "New nodes must start fully unseen");

		map.MarkSeen(0);
		map.MarkSeen(5);	// 範囲外の番号は無視される
		Require(map.GetNodes()[0].unseen == 0.0f && map.GetNodes()[1].unseen == 1.0f, "Only the seen node must reset to zero");

		map.IncreaseUnseen(0.25f);
		Require(std::fabs(map.GetNodes()[0].unseen - 0.25f) <= MathUtility::ZeroEpsilon, "Unseen must grow by the given amount");
		Require(map.GetNodes()[1].unseen == 1.0f, "Unseen must not exceed one");
	}

	/**
	 * @brief 敵の視界で、正面のノードだけが見え、壁の奥と背後は見えないこと、
	 * 未確認度が時間で戻ること、レイの本数の上限と、場所の確認を止めるデバッグ設定を確かめる
	 */
	void TestObservation(Scene* scene)
	{
		BuildFixtureNavigation();

		// マスの中心に立たせ、正面1マス・3マス先のノードがちょうど視線の上に来るようにする。
		// 机（x 2～6、z 6～9）の下はNavMeshに穴が空いてノードが無いため、机と重ならない列に立たせる。
		const Vector3 center(8.5f, 0.0f, 3.5f);
		GameObject* enemy = GameObject::Instantiate("Observer");
		enemy->GetTransform()->SetLocalPosition(center);

		Vector3 forward = enemy->GetTransform()->GetForward();
		forward.y = 0.0f;
		forward.Normalize();

		// 正面2マス先に、視線をふさぐ薄い壁を置く。NavMeshは焼き直さないため、壁の奥にもノードは残る。
		GameObject* wall = GameObject::Instantiate("Wall");
		wall->GetTransform()->SetLocalPosition(center + forward * 2.0f + Vector3(0.0f, 1.5f, 0.0f));
		if (std::fabs(forward.x) > std::fabs(forward.z))
		{
			wall->AddComponent<BoxCollider>()->SetSize(0.2f, 3.0f, 8.0f);
		}
		else
		{
			wall->AddComponent<BoxCollider>()->SetSize(8.0f, 3.0f, 0.2f);
		}

		auto* vision = enemy->AddComponent<EnemyVision>();
		vision->LoadComponent({ { "ViewDistance", 4.0f }, { "ViewAngle", 90.0f }, { "EyeHeight", 1.6f }, { "DrawVision", false } });
		auto* awareness = enemy->AddComponent<EnemyAreaAwareness>();
		awareness->LoadComponent({ { "NodeSpacing", FixtureSpacing }, { "ProbeHeight", 0.5f }, { "MaxRaycastsPerFrame", 1024 }, { "UnseenRecoveryTime", 60.0f } });
		// 作ったばかりのGameObjectはワールド行列が更新されておらず、壁のColliderが原点にあるものとしてレイが判定されるため、Editの更新を1回通す。
		scene->StartEditor();
		scene->UpdateEditor(0.0f);
		enemy->StartRuntime();

		const Vector3 nearAhead = center + forward * 1.0f;
		const Vector3 behindWall = center + forward * 3.0f;
		const Vector3 behindEnemy = center - forward * 3.0f;
		const AreaAwarenessMap& map = awareness->GetMap();

		// 経過時間0で1フレーム進め、構築と観測だけを行う。
		awareness->UpdateRuntime(0.0f);
		Require(awareness->GetGridState() == AreaGridState::Built, "Observer grid must build");
		Require(DistanceToNearestNode(map, behindWall) < FixtureSpacing * 0.5f, "The probe behind the wall must be on a node");
		Require(UnseenNear(map, nearAhead) <= MathUtility::ZeroEpsilon, "A node in front of the enemy must be seen");
		Require(UnseenNear(map, behindWall) == 1.0f, "A node behind the wall must stay unseen");
		Require(UnseenNear(map, behindEnemy) == 1.0f, "A node behind the enemy must stay unseen");

		// 場所の確認を止めている間は見えなくなり、未確認度は戻るまでの秒数の割合だけ増える。
		EnemyPerceptionDebugSettings::SetAreaObservationBlocked(true);
		awareness->UpdateRuntime(30.0f);
		Require(std::fabs(UnseenNear(map, nearAhead) - 0.5f) <= MathUtility::ZeroEpsilon, "Unseen must recover by half in half of the recovery time");
		Require(awareness->GetNodesInView() == 0, "Blocked observation must not count nodes in view");
		EnemyPerceptionDebugSettings::SetAreaObservationBlocked(false);

		// レイを1フレーム1本に制限すると、1フレームで見えるノードは1つまでになる。
		// 経過時間60秒で全ノードを未確認に戻してから観測する。
		awareness->LoadComponent({ { "MaxRaycastsPerFrame", 1 } });
		awareness->UpdateRuntime(60.0f);
		Require(CountSeenNodes(map) <= 1, "Only one node may be checked per frame with a budget of one ray");
		const int nodesInView = awareness->GetNodesInView();
		Require(nodesInView > 1, "Several nodes must be in view");

		// 視野内のノードの数だけフレームを進めれば、上限1本でも全員に順番が回る。
		for (int frame = 0; frame < nodesInView; ++frame)
		{
			awareness->UpdateRuntime(0.0f);
		}
		Require(UnseenNear(map, nearAhead) <= MathUtility::ZeroEpsilon, "Round robin must eventually check the node in front");
		Require(UnseenNear(map, behindWall) == 1.0f, "Round robin must not mark nodes behind the wall as seen");

		std::cout << "Observation: " << nodesInView << " nodes in view, " << CountSeenNodes(map) << " seen after the round robin\n";
		EnemyPerceptionDebugSettings::SetAreaObservationBlocked(false);
		enemy->Destroy();
		wall->Destroy();
	}

	/**
	 * @brief AlphaSceneの敵で観測を動かし、レイ1本あたりと1フレームあたりの処理時間を表示する
	 * @param projectDir シーンのJSONを読むための作業フォルダー
	 */
	void ReportAlphaSceneObservationCost(const std::filesystem::path& projectDir)
	{
		auto& manager = SceneManager::GetInstance();
		std::filesystem::current_path(projectDir);
		manager.RequestChangeScene(SceneName::Alpha);
		manager.ApplyPendingChanges();
		Scene* scene = manager.GetCurrentScene();
		Require(scene != nullptr, "AlphaScene must load");
		// 読み込み直後はワールド行列が単位行列のままなので、Editの開始と更新を1回行ってからレイを飛ばす。
		scene->StartEditor();
		scene->UpdateEditor(0.0f);

		GameObject* enemy = nullptr;
		for (GameObject* object : scene->GetRawCurrentSceneGameObjects())
		{
			if (object && object->GetComponent<EnemyVision>())
			{
				enemy = object;
				break;
			}
		}
		Require(enemy != nullptr, "AlphaScene must contain the enemy");

		EnemyVision* vision = enemy->GetComponent<EnemyVision>();
		auto* awareness = enemy->GetComponent<EnemyAreaAwareness>();
		if (!awareness)
		{
			awareness = enemy->AddComponent<EnemyAreaAwareness>();
		}
		// レイの上限は初期値のまま測り、本番の設定での1フレームの負荷を確かめる。
		awareness->LoadComponent({ { "NodeSpacing", AlphaSpacing } });
		vision->StartRuntime();
		awareness->StartRuntime();
		awareness->UpdateRuntime(0.0f);
		Require(awareness->GetGridState() == AreaGridState::Built, "AlphaScene observer grid must build");

		// レイ1本あたりの時間は、視野に関係なく全ノードへレイを飛ばして平均する。
		EnemyVision::EyePose eye;
		Require(vision->TryGetEyePose(eye), "Enemy eye pose");
		const std::vector<AreaAwarenessMap::Node>& nodes = awareness->GetMap().GetNodes();
		int visibleCount = 0;
		const auto rayStart = std::chrono::steady_clock::now();
		for (const AreaAwarenessMap::Node& node : nodes)
		{
			if (vision->HasLineOfSight(eye, node.position + Vector3(0.0f, 4.0f, 0.0f)))
			{
				++visibleCount;
			}
		}
		const auto rayEnd = std::chrono::steady_clock::now();
		const double rayMicroseconds = std::chrono::duration<double, std::micro>(rayEnd - rayStart).count() / static_cast<double>(nodes.size());

		// 1フレームあたりの時間は、未確認度の増加・観測・ヒートマップの転送をまとめて測る。
		constexpr int FrameCount = 120;
		const auto frameStart = std::chrono::steady_clock::now();
		for (int frame = 0; frame < FrameCount; ++frame)
		{
			awareness->UpdateRuntime(1.0f / 60.0f);
		}
		const auto frameEnd = std::chrono::steady_clock::now();
		const double frameMilliseconds = std::chrono::duration<double, std::milli>(frameEnd - frameStart).count() / FrameCount;

		std::cout << "AlphaScene observation: " << nodes.size() << " nodes, " << awareness->GetNodesInView() << " in view, "
			<< visibleCount << " with line of sight from the start pose; " << rayMicroseconds << " us per ray, "
			<< frameMilliseconds << " ms per frame with the default ray budget\n";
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
		TestUnseenValues();
		TestWalkableWithin();
		TestGridOnFixture();
		Scene* scene = OpenEmptyScene(projectDir, outputDir / "fixture", SceneName::Title);
		TestComponentRefresh(scene);
		scene = OpenEmptyScene(projectDir, outputDir / "fixture", SceneName::Title);
		TestObservation(scene);
		ReportAlphaSceneGrid(outputDir);
		ReportAlphaSceneObservationCost(projectDir);

		manager.Uninit();
		std::cout << "PASS: map edges, unseen values, walkable-within checks, grid through a narrow door without crossing walls or table tops, "
			"rebuild on spacing/NavMesh changes and when the enemy leaves the grid, observation with walls, budget and debug block, "
			"AlphaScene grid and observation cost\n";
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
