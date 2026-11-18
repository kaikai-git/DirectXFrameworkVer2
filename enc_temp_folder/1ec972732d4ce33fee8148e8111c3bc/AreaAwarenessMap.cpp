#include "AreaAwarenessMap.h"
#include "Physics/MathUtility.h"
#include <algorithm>
#include <cmath>

namespace
{
	// 存在確率を隣へ流すときの、直交方向と斜め方向の重み。
	// 斜めの隣は距離が√2倍あるため、同じ重みで流すと斜め方向へ速く広がり、四角く広がってしまう。
	// 斜めを直交の半分にすると、格子の向きによる広がり方の偏りが最も小さくなり、丸く広がる。
	constexpr float StraightPresenceWeight = 1.0f;
	constexpr float DiagonalPresenceWeight = 0.5f;

	// 1フレームで存在確率を広げる回数の上限。
	// フレームが大きく止まった場合や、ノード間隔に比べて広げる量が大きすぎる場合に、1フレームの処理が際限なく長くならないようにする。
	// 上限に達した分は広げずに捨てるため、その場合は本来より狭く広がる。
	constexpr int MaxPresenceDiffusionSteps = 32;

	/**
	 * @brief 隣接の向きに応じた、存在確率を流す重みを返す
	 * @param isDiagonal 格子の斜め方向の隣接か
	 * @return 直交方向なら1、斜め方向なら0.5
	 */
	float GetPresenceWeight(bool isDiagonal)
	{
		return isDiagonal ? DiagonalPresenceWeight : StraightPresenceWeight;
	}
}

void AreaAwarenessMap::Clear()
{
	mNodes.clear();
	mEdges.clear();
	mNeighbors.clear();
	mHasPresence = false;
	mPresenceScratch.clear();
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
	mNodes[nodeIndex].presence = 0.0f;
}

void AreaAwarenessMap::ConcentratePresence(int nodeIndex)
{
	if (!IsValidIndex(nodeIndex))
	{
		return;
	}

	for (Node& node : mNodes)
	{
		node.presence = 0.0f;
	}

	//playerがいるノードのみ存在確率を1にする
	mNodes[nodeIndex].presence = 1.0f;
	mHasPresence = true;
}

void AreaAwarenessMap::DiffusePresence(float amount)
{
	if (!mHasPresence || amount <= 0.0f)
	{
		return;
	}

	// 隣接の重みの合計が最も大きいノードを探す。そのノードは1回で最も多くの確率を周りへ流すため、安定して広げられる量の上限を決める。
	float maxWeightSum = 0.0f;
	for (const std::vector<Neighbor>& neighbors : mNeighbors)
	{
		float weightSum = 0.0f;
		for (const Neighbor& neighbor : neighbors)
		{
			weightSum += GetPresenceWeight(neighbor.isDiagonal);
		}
		maxWeightSum = (std::max)(maxWeightSum, weightSum);
	}

	// 隣接が1本も無いグリッドでは、確率を流す先が無い。
	if (maxWeightSum <= 0.0f)
	{
		return;
	}

	// 1回でノードから流れ出る量は、amountに隣接の重みの合計を掛けた割合になる。
	// これが1を超えると持っている以上に流れて負になり、0.5を超えると、隣と値を交互に入れ替えるように振動することがある。
	// 流れ出る割合が0.5以下になるよう1回の量を抑え、どのノードにも元の値の半分以上が残るようにする。
	const float maxStepAmount = 0.5f / maxWeightSum;
	const int stepCount = std::clamp(static_cast<int>(std::ceil(amount / maxStepAmount)), 1, MaxPresenceDiffusionSteps);

	// 回数の上限で打ち切った場合でも、1回の量は安定する上限を超えないようにする。
	const float stepAmount = (std::min)(amount / static_cast<float>(stepCount), maxStepAmount);

	for (int step = 0; step < stepCount; ++step)
	{
		// 流量を求める途中でノードの値を書き換えると、先に処理した隣接の結果が後の隣接に影響し、
		// 隣接の並び順で広がり方が偏る。広げる前の値を控えておき、すべての隣接の流量を同じ時点の値から求める。
		mPresenceScratch.resize(mNodes.size());
		for (std::size_t index = 0; index < mNodes.size(); ++index)
		{
			mPresenceScratch[index] = mNodes[index].presence;
		}

		for (const Edge& edge : mEdges)
		{
			// 確率の高い側から低い側へ、差に比例した量を流す。
			// 片方から引いた量をそのままもう片方へ足すため、何回広げても全体の合計は変わらない。
			const float flow = stepAmount * GetPresenceWeight(edge.isDiagonal) * (mPresenceScratch[edge.nodeA] - mPresenceScratch[edge.nodeB]);
			mNodes[edge.nodeA].presence -= flow;
			mNodes[edge.nodeB].presence += flow;
		}
	}
}

void AreaAwarenessMap::NormalizePresence()
{
	if (!mHasPresence)
	{
		return;
	}

	float total = 0.0f;
	for (const Node& node : mNodes)
	{
		total += node.presence;
	}

	// 見える場所の確率をほぼすべて消した場合、残りは丸め誤差程度しかない。
	// それを1へ引き伸ばすと誤差を拡大するだけで意味のある推測にならないため、どこにいるか分からなくなったとして追跡をやめる。
	if (total <= MathUtility::ZeroEpsilon)
	{
		for (Node& node : mNodes)
		{
			node.presence = 0.0f;
		}
		mHasPresence = false;
		return;
	}

	// 残った確率の比を保ったまま合計を1へ戻し、消えた分を残った場所へ比例して配り直す。
	const float scale = 1.0f / total;
	for (Node& node : mNodes)
	{
		node.presence *= scale;
	}
}

float AreaAwarenessMap::GetPeakPresence() const
{
	float peak = 0.0f;
	for (const Node& node : mNodes)
	{
		peak = (std::max)(peak, node.presence);
	}
	return peak;
}
