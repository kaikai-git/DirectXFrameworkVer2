#pragma once
#include <SimpleMath.h>
#include <vector>

/**
 * @brief 敵が「どこを見たか」「プレイヤーがどこにいそうか」を記録するための、歩ける場所に並べたノードの集まり
 * ノードと隣接関係だけを持ち、NavMeshやシーンには依存しない。
 * NavMeshからの生成はAreaAwarenessGridBuilderが行う
 */
class AreaAwarenessMap
{
public:
	/** @brief 歩ける場所に置いた1つの地点 */
	struct Node
	{
		DirectX::SimpleMath::Vector3 position;	//NavMesh上のワールド座標
	};

	/** @brief 2つのノードの間を直接移動できることを表す隣接関係。同じ組み合わせは1本だけ持つ */
	struct Edge
	{
		int nodeA = -1;				//片方のノード
		int nodeB = -1;				//もう片方のノード
		bool isDiagonal = false;	//格子の斜め方向の隣接か。直交方向より距離が長いため、拡散の重みや描画の濃さを変えるのに使う
	};

	/** @brief あるノードから見た隣接ノード 
	ノードnの隣をすぐに取り出すために必要*/
	struct Neighbor
	{
		int nodeIndex = -1;			//隣接しているノード
		bool isDiagonal = false;	//格子のななめか
	};

	void Clear();

	/**
	 * @brief ノードを追加する
	 * @param position ノードのワールド座標
	 * @return 追加したノードの番号
	 */
	int AddNode(const DirectX::SimpleMath::Vector3& position);

	/**
	 * @brief 2つのノードを隣接させる
	 *
	 * 確率の拡散はどちらの向きにも進むため、両方のノードの隣接一覧へ登録する。
	 * 範囲外の番号や同じノード同士は登録しない。
	 * @param nodeA 一方のノードの番号
	 * @param nodeB もう一方のノードの番号
	 * @param isDiagonal 格子の斜め方向の隣接か
	 */
	void AddEdge(int nodeA, int nodeB, bool isDiagonal);

	/**
	 * @brief 指定座標に最も近いノードを探す
	 * @param position 基準となるワールド座標
	 * @return 最も近いノードの番号。ノードが無い場合は-1
	 */
	int FindNearestNode(const DirectX::SimpleMath::Vector3& position) const;

	const std::vector<Node>& GetNodes() const { return mNodes; }
	const std::vector<Edge>& GetEdges() const { return mEdges; }
	const std::vector<Neighbor>& GetNeighbors(int nodeIndex) const { return mNeighbors[nodeIndex]; }
	int GetNodeCount() const { return static_cast<int>(mNodes.size()); }
	int GetEdgeCount() const { return static_cast<int>(mEdges.size()); }

private:
	/**
	 * @brief ノードが評価できる正しい値か
	 * @param nodeIndex ノード番号
	 * @return 正しいかの結果
	 */
	bool IsValidIndex(int nodeIndex) const { return nodeIndex >= 0 && nodeIndex < GetNodeCount(); }

	std::vector<Node> mNodes;						//敵の位置から歩いて行ける場所のノード
	std::vector<Edge> mEdges;						//描画など、隣接関係を1本ずつ列挙したい処理のために重複なしで持つ
	std::vector<std::vector<Neighbor>> mNeighbors;	//ノードごとの隣接一覧。mNodesと同じ番号で引く
};
