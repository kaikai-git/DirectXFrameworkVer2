#include "AreaAwarenessGridBuilder.h"
#include "AreaAwarenessMap.h"
#include "NavigationSystem.h"
#include "Physics/MathUtility.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <unordered_map>
#include <utility>
#include <vector>

using DirectX::SimpleMath::Vector3;

// このファイルの中だけで使う定数と関数。ヘッダーに出さず、Build以外から呼べないようにする。
namespace
{
	// 隣のノードへ直進できない場合に、NavMesh上の経路の長さが直線距離の何倍までなら直接移動できるとみなすか。
	// ドアの細い帯へ吸着したノードや、凹んだ角の周りのように、少し曲がれば通れる隣接は拾い、
	// 壁の反対側へドアを経由して大きく回り込む経路は隣接として扱わない。
	// 経路は直線より短くならないため、1.0以下にすると直進できる隣接しか残らない。
	// そうなると、ドアの帯がずれた場所でつながりが途切れ、その先の部屋にノードが広がらなくなる。
	constexpr float MaxLinkDetourRatio = 1.5f;

	// 位置に対応するノードを探すときに候補にする範囲の、ノード間隔に対する倍率。
	// 格子1つに1つのノードを置くため、歩ける場所ならふつうは1つ分の間隔以内にノードがある。
	// 壁際でノードが格子の中心からずれている場合も拾えるよう、2つ分の範囲を候補にする。
	constexpr float NodeSearchRadiusRatio = 2.0f;

	/** @brief 隣接を調べる格子の向き */
	struct GridOffset
	{
		int x;
		int z;
		bool isDiagonal;
	};

	constexpr GridOffset NeighborOffsets[] =
	{
		{ 1, 0, false },	
		{ -1, 0, false },
		{ 0, 1, false },
		{ 0, -1, false },
		{ 1, 1, true },
		{ 1, -1, true },
		{ -1, 1, true },
		{ -1, -1, true },
	};

	/** @brief 構築中に調べた格子の情報 */
	struct CellInfo
	{
		bool hasPoint = false;		//格子の範囲内にNavMeshがあり、ノードを置く位置が決まったか
		Vector3 point;				//ノードを置く位置
		int nodeIndex = -1;			//開始位置から隣接をたどって届き、グリッドへ追加したノードの番号。届いていなければ-1
		bool isExpanded = false;	//この格子から周りの格子への隣接を調べ終えたか 同じ組合わせで登録しないように
	};

	/**
	 * @brief 格子の番号を、調べた格子を引く表のキーへまとめる
	 * @param cellX X方向の格子の番号
	 * @param cellZ Z方向の格子の番号
	 * @return 2つの番号を上位と下位の32bitへ詰めた値
	 */
	std::int64_t ToCellKey(int cellX, int cellZ)
	{
		return (static_cast<std::int64_t>(cellX) << 32) | static_cast<std::uint32_t>(cellZ);
	}

	/**
	 * @brief 隣の格子の2つのノードの間を、NavMesh上で直接移動できるか調べる
	 * @param from 一方のノードの座標
	 * @param to もう一方のノードの座標
	 * @return 直進できる場合、または直線距離に近い長さの経路で移動できる場合はtrue
	 */
	bool CanMoveDirectly(const Vector3& from, const Vector3& to)
	{
		const NavigationSystem& navigation = NavigationSystem::GetInstance();

		// ほとんどの隣接は部屋の中で直進できるため、経路を調べるより軽い直進判定で先に確かめる。
		if (navigation.IsStraightWalkable(from, to))
		{
			return true;
		}

		// ドアの帯がノード同士を結ぶ直線から少しずれている場合などは、直進できなくても短い経路で通れる。
		const float maxPathLength = Vector3::Distance(from, to) * MaxLinkDetourRatio;
		return navigation.IsWalkableWithin(from, to, maxPathLength);
	}
}

namespace AreaAwarenessGridBuilder
{
	AreaGridState Build(float nodeSpacing, const Vector3& startPosition, AreaAwarenessMap& outMap)
	{
		outMap.Clear();

		const NavigationSystem& navigation = NavigationSystem::GetInstance();
		Vector3 boundsMin;
		Vector3 boundsMax;
		if (!navigation.IsReady() || !navigation.GetNavMeshBounds(boundsMin, boundsMax))
		{
			return AreaGridState::NavMeshNotReady;
		}

		// 間隔が0に近いと格子の番号が求められないため、ノードを置けない扱いにする。
		if (nodeSpacing <= MathUtility::ZeroEpsilon)
		{
			return AreaGridState::NoNodes;
		}

		// 検索の基準を範囲の最も低い高さに置き、縦方向は範囲の上端まで届かせる。
		// 机の上などにNavMeshの小島があっても、Detourは基準に近い面を選ぶため、同じ格子にある床の方を優先して拾える。
		// 上下の範囲が無い平らなNavMeshでもポリゴンと重なるよう、縦方向の検索距離にはノード間隔分の余裕を足す。
		const float searchHeight = boundsMin.y;
		const Vector3 searchHalfExtents(nodeSpacing * 0.5f,(boundsMax.y - boundsMin.y) + nodeSpacing,nodeSpacing * 0.5f);

		// 格子の境界は、NavMeshの範囲の端ではなくワールド座標のnodeSpacingの倍数にそろえる。
		// NavMeshを焼き直して範囲が少し変わってもノードの位置がずれず、調整の前後で表示を見比べやすくするため。
		auto toCellIndex = [nodeSpacing](float coordinate)
		{
			return static_cast<int>(std::floor(coordinate / nodeSpacing));
		};

		// 広い屋外の地面まで格子を用意すると数万個になるため、隣接をたどって届いた格子だけを調べて記録する。
		// unordered_mapの要素への参照は、要素を追加して表が作り直されても無効にならないため、展開中の格子を参照で持ち続けられる。
		std::unordered_map<std::int64_t, CellInfo> cells;
		auto queryCell = [&](int cellX, int cellZ) -> CellInfo&
		{
			const auto [iterator, isInserted] = cells.try_emplace(ToCellKey(cellX, cellZ));
			CellInfo& cell = iterator->second;
			if (!isInserted)
			{
				return cell;
			}

			const Vector3 cellCenter(
				(static_cast<float>(cellX) + 0.5f) * nodeSpacing,
				searchHeight,
				(static_cast<float>(cellZ) + 0.5f) * nodeSpacing);

			// 格子の中心がNavMesh上にあるかだけで判定すると、壁から削られて細くなったドアの帯が格子の端をかすめる場合に取りこぼし、
			// 部屋同士がつながらなくなる。格子の範囲内で中心に最も近い点へ吸着させ、帯の上にもノードを置けるようにする。
			cell.hasPoint = navigation.FindNearestPointWithinExtents(cellCenter, searchHalfExtents, cell.point);
			return cell;
		};

		// 開始の格子だけは、格子の中心ではなく開始位置に最も近いNavMesh上の点を使う。
		// 壁際に立つ敵の格子が壁の反対側にまたがっている場合、中心に近い点が反対側の部屋になり、別の部屋から広げてしまうため。
		// 敵がNavMeshから大きく離れた場所に置かれている場合は、どこから広げるべきか分からないためノードを置かない。
		Vector3 startPoint;
		const Vector3 startHalfExtents(nodeSpacing, nodeSpacing, nodeSpacing);
		if (!navigation.FindNearestPointWithinExtents(startPosition, startHalfExtents, startPoint))
		{
			return AreaGridState::NoNodes;
		}

		const int startCellX = toCellIndex(startPoint.x);
		const int startCellZ = toCellIndex(startPoint.z);

		CellInfo& startCell = cells[ToCellKey(startCellX, startCellZ)];
		startCell.hasPoint = true;
		startCell.point = startPoint;
		startCell.nodeIndex = outMap.AddNode(startPoint);

		// 開始位置に近い順に広げる。先に届いた格子から順に隣を調べることで、上限に達して打ち切った場合も敵の周りから埋まる。
		std::vector<std::pair<int, int>> pendingCells;
		pendingCells.emplace_back(startCellX, startCellZ);

		//幅優先探索で埋めていく
		for (std::size_t head = 0; head < pendingCells.size(); ++head)
		{
			//構造化束縛でpendingCells[head]に入っている2つの値の組を、cellXとcellZという2つの変数に分けて取り出す
			const auto [cellX, cellZ] = pendingCells[head];
			CellInfo& current = cells[ToCellKey(cellX, cellZ)];
			current.isExpanded = true;

			//8方向のセルを調べる
			for (const GridOffset& offset : NeighborOffsets)
			{
				CellInfo& neighbor = queryCell(cellX + offset.x, cellZ + offset.z);

				// 展開済みの格子との組み合わせは、その格子を展開したときに調べているため、同じ隣接を2回調べない。
				if (!neighbor.hasPoint || neighbor.isExpanded)
				{
					continue;
				}

				if (!CanMoveDirectly(current.point, neighbor.point))
				{
					continue;
				}

				// 初めて届いた格子だけをノードにして展開待ちへ積む。
				// 他の格子から先に届いていた場合は、ノードは作らず隣接だけを追加する。
				if (neighbor.nodeIndex < 0)
				{
					// 上限に達した場合は、ここまでに作ったノードと隣接を残して打ち切る。
					if (outMap.GetNodeCount() >= MaxNodeCount)
					{
						return AreaGridState::NodeLimitReached;
					}

					neighbor.nodeIndex = outMap.AddNode(neighbor.point);
					pendingCells.emplace_back(cellX + offset.x, cellZ + offset.z);
				}

				outMap.AddEdge(current.nodeIndex, neighbor.nodeIndex, offset.isDiagonal);
			}
		}

		return AreaGridState::Built;
	}

	int FindNodeForPosition(const AreaAwarenessMap& map, float nodeSpacing, const Vector3& position)
	{
		const NavigationSystem& navigation = NavigationSystem::GetInstance();
		Vector3 boundsMin;
		Vector3 boundsMax;
		if (map.GetNodeCount() == 0 || nodeSpacing <= MathUtility::ZeroEpsilon ||
			!navigation.IsReady() || !navigation.GetNavMeshBounds(boundsMin, boundsMax))
		{
			return -1;
		}

		// プレイヤーの座標は体の中心にあり床より高いため、そのまま近い面を探すと、床より机の天板の方が近くなることがある。
		// 壁際ではプレイヤーがNavMeshの縁（壁からエージェントの半径だけ削られた位置）より壁側に立てるため、横方向にも少し余裕を持たせる。
		const Vector3 searchCenter(position.x, boundsMin.y, position.z);
		const Vector3 searchHalfExtents(nodeSpacing * 0.5f, (boundsMax.y - boundsMin.y) + nodeSpacing, nodeSpacing * 0.5f);
		Vector3 navPoint;

		//プレイヤーの知覚に歩ける床が全くない時
		if (!navigation.FindNearestPointWithinExtents(searchCenter, searchHalfExtents, navPoint))
		{
			return -1;
		}

		// 近い順に、直接移動できるかを確かめる。経路の判定はノードの数だけ行うと重いため、候補を近くのノードに絞ってから調べる。
		const float searchRadius = nodeSpacing * NodeSearchRadiusRatio;
		const float searchRadiusSquared = searchRadius * searchRadius;
		std::vector<std::pair<float, int>> candidates;	//ノードまでの距離の2乗と、ノードの番号の組
		const std::vector<AreaAwarenessMap::Node>& nodes = map.GetNodes();

		//Playerの近くノードだけを候補に入れる
		for (int index = 0; index < map.GetNodeCount(); ++index)
		{
			const float distanceSquared = Vector3::DistanceSquared(navPoint, nodes[index].position);
			if (distanceSquared <= searchRadiusSquared)
			{
				candidates.emplace_back(distanceSquared, index);
			}
		}

		//近い順にソート
		std::sort(candidates.begin(), candidates.end());

		//近い順に確かめ、最初に行けたノードを返す
		for (const auto& [distanceSquared, nodeIndex] : candidates)
		{
			// 近くても壁の反対側のノードは、ドアを回り込まないと届かないため、この判定で除かれる。
			if (CanMoveDirectly(nodes[nodeIndex].position, navPoint))
			{
				return nodeIndex;
			}
		}

		// 近くのノードがどれも直接移動できない場合は、グリッドを広げきれなかった場所や、敵が歩いて行けない場所にいる。
		return -1;
	}
}
