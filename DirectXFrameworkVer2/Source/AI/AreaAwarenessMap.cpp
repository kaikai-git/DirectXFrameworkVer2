#include "AreaAwarenessMap.h"
#include <algorithm>

void AreaAwarenessMap::Clear()
{
	mNodes.clear();
	mEdges.clear();
	mNeighbors.clear();
}

int AreaAwarenessMap::AddNode(const DirectX::SimpleMath::Vector3& position)
{
	Node node;
	node.position = position;
	mNodes.emplace_back(node);
	mNeighbors.emplace_back();
	return GetNodeCount() - 1;
}

void AreaAwarenessMap::AddEdge(int nodeA, int nodeB, bool isDiagonal)
{
	if (!IsValidIndex(nodeA) || !IsValidIndex(nodeB) || nodeA == nodeB)
	{
		return;
	}

	Edge edge;
	edge.nodeA = nodeA;
	edge.nodeB = nodeB;
	edge.isDiagonal = isDiagonal;
	mEdges.push_back(edge);

	mNeighbors[nodeA].push_back({ nodeB, isDiagonal });
	mNeighbors[nodeB].push_back({ nodeA, isDiagonal });
}

int AreaAwarenessMap::FindNearestNode(const DirectX::SimpleMath::Vector3& position) const
{
	int nearestIndex = -1;					//いままで一番近いノードの番号。-1はまだ候補が無いことを表す
	float nearestDistanceSquared = 0.0f;	//そのノードまでの距離の2乗。候補が無い間は使わない

	//全ノードを線形探索して距離を調べる
	for (int index = 0; index < GetNodeCount(); ++index)
	{
		const float distanceSquared = DirectX::SimpleMath::Vector3::DistanceSquared(position, mNodes[index].position);

		// すでに候補があり、今のノードが候補より近くなければ、入れ替えずに次のノードへ進む。
		// 候補がまだ無いときは比べる相手がいないため、最初のノードは必ず候補にする。
		if (nearestIndex >= 0 && distanceSquared >= nearestDistanceSquared)
		{
			continue;
		}

		//一番近いノードを入れ替え
		nearestIndex = index;
		nearestDistanceSquared = distanceSquared;
	}

	return nearestIndex;
}

void AreaAwarenessMap::IncreaseUnseen(float amount)
{
	for (Node& node : mNodes)
	{
		// Windowsのminマクロに置き換えられないよう、関数名を括弧で囲む。
		node.unseen = (std::min)(node.unseen + amount, 1.0f);
	}
}

void AreaAwarenessMap::MarkSeen(int nodeIndex)
{
	if (!IsValidIndex(nodeIndex))
	{
		return;
	}

	mNodes[nodeIndex].unseen = 0.0f;
}
