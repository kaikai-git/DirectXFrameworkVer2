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
	/** @brief 歩ける場所に置いた1つの地点と、敵がそこをどれだけ見ていないか、プレイヤーがそこにいそうか */
	struct Node
	{
		DirectX::SimpleMath::Vector3 position;	//NavMesh上のワールド座標
		// 未確認度（0～1）。敵が見ると0に戻り、時間とともに1へ近づく。巡回で優先して見に行く場所を選ぶのに使う。
		// 作ったばかりのグリッドではどこもまだ見ていないため、最大の1から始める。
		float unseen = 1.0f;
		// 存在確率。見失ったプレイヤーがこのノードにいる確率で、追跡中は全ノードの合計が1になる。
		// まだプレイヤーを見ていない間は、どこにいるか推測する手掛かりが無いため、すべて0にしておく。
		float presence = 0.0f;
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
	 * どちらのノードから隣を調べても見つかるよう、両方のノードの隣接一覧へ登録する。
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

	/**
	 * @brief すべてのノードの未確認度を、時間の経過に合わせて増やす
	 *
	 * 見てから時間がたった場所ほど、プレイヤーが入り込んでいる可能性が高まるため、もう一度見に行く優先度を上げる。
	 * 1を超えないように収める。
	 * @param amount 増やす量。増える速さに経過時間を掛けた値を渡す
	 */
	void IncreaseUnseen(float amount);

	/**
	 * @brief 敵が見たノードの未確認度と存在確率を0に戻す
	 *
	 * 見通せたノードにプレイヤーがいれば見つかっていたはずなので、そこにはいないとして存在確率も消す。
	 * 消した分は他のノードへ配り直していないため、観測を終えたらNormalizePresenceで合計を1へ戻す。
	 * 範囲外の番号は無視する。
	 * @param nodeIndex 見たノードの番号
	 */
	void MarkSeen(int nodeIndex);

	/**
	 * @brief プレイヤーの居場所が分かったときに、存在確率をすべて指定したノードへ集める
	 *
	 * それまでの推測より、実際に見た位置の方が確かなため、他のノードの確率は捨てる。
	 * 範囲外の番号は無視する。
	 * @param nodeIndex プレイヤーがいるノードの番号
	 */
	void ConcentratePresence(int nodeIndex);

	/**
	 * @brief 見失ったプレイヤーが動ける分だけ、存在確率を隣接するノードへ広げる
	 *
	 * 隣接ごとに、両側のノードの確率の差に比例した量を高い方から低い方へ流すため、全体の合計は変わらない。
	 * 一度に流しすぎると確率が負になったり振動したりするため、量が多い場合は何回かに分けて広げる。
	 * プレイヤーを見ていない間は広げる確率が無いため、何もしない。
	 * @param amount 隣接の両側の確率の差のうち、直交方向の隣へ流す割合。斜めの隣にはこの半分を流す
	 * ここ斜めの隣と普通の隣同じ量でも良いかも
	 */
	void DiffusePresence(float amount);

	/**
	 * @brief 存在確率の合計を1へそろえ直す
	 *
	 * 見た場所の確率を消すと、残った場所にいる確率が相対的に上がる。その上がり方を、残った確率の比を保ったまま反映する。
	 * 全ノードの存在確率がほとんど残っていない場合は、どこにいるか推測できなくなったとして追跡をやめ、すべて0に戻す。
	 */
	void NormalizePresence();

	/**
	 * @brief 最も高い存在確率を求める
	 * @return 全ノードの存在確率の最大値。追跡していない場合は0
	 */
	float GetPeakPresence() const;

	/**
	 * @brief 見失ったプレイヤーを探しに行く先として、存在確率が高く、隣接をたどって近いノードを選ぶ
	 *
	 * 確率が最も高い場所だけで選ぶと、わずかな差で遠い部屋へ向かい、近くを確かめないまま行き来してしまう。
	 * そのため確率を距離で割り引き、「確率 ÷ (1 ＋ 距離 ÷ distanceScale)」が最も大きいノードを選ぶ。
	 * 距離は直線ではなく隣接をたどって測るため、壁の向こうのノードはドアを回り込む分だけ遠いものとして扱う。
	 * @param startNode 敵がいるノードの番号
	 * @param distanceScale 確率を割り引く距離の目安。この距離だけ離れたノードは、確率が半分のすぐそばのノードと同じ評価になる。0以下なら距離を考えない
	 * @param excludedNodes 経路を作れなかったなど、行き先に選ばないノードの番号
	 * @return 選んだノードの番号。推測していない場合、開始ノードが範囲外の場合、確率があり歩いて行けるノードが無い場合は-1
	 */
	int FindSearchTarget(int startNode, float distanceScale, const std::vector<int>& excludedNodes) const;

	/**
	 * @brief 巡回で次に見に行く先として、長く見ていない場所で、隣接をたどって近いノードを選ぶ
	 *
	 * FindSearchTargetと同じく、未確認度を「未確認度 ÷ (1 ＋ 距離 ÷ distanceScale)」で割り引き、最も評価の高いノードを選ぶ。
	 * 割り引かないと、少しでも長く見ていない遠くの場所へ、近くを素通りして向かってしまう。
	 * 見たばかり（未確認度0）のノードと、minPathDistanceより近いノードは選ばない。
	 * 近すぎるノードは着いた後の見回しで見える範囲にあり、そこへ数歩だけ歩いては止まると、その場で足踏みしているように見えるため。
	 * 存在確率と違い、プレイヤーを見ていなくても選べる。
	 * @param startNode 敵がいるノードの番号
	 * @param distanceScale 未確認度を割り引く距離の目安。この距離だけ離れたノードは、未確認度が半分のすぐそばのノードと同じ評価になる。0以下なら距離を考えない
	 * @param minPathDistance 行き先にする最短の距離（隣接をたどった距離）
	 * @param excludedNodes 経路を作れなかったなど、行き先に選ばないノードの番号
	 * @return 選んだノードの番号。開始ノードが範囲外の場合や、条件に合うノードが無い場合は-1
	 */
	int FindPatrolTarget(int startNode, float distanceScale, float minPathDistance, const std::vector<int>& excludedNodes) const;

	/** @brief プレイヤーを見失った後も、どこにいそうかを推測し続けているか */
	bool HasPresence() const { return mHasPresence; }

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

	/**
	 * @brief 開始ノードから各ノードまで、隣接をたどった最短距離を求める
	 * @param startNode 開始ノードの番号。範囲内であること
	 * @return ノードと同じ番号で引ける距離の配列。隣接でつながっていないノードは、どの距離よりも大きい値になる
	 */
	std::vector<float> ComputePathDistances(int startNode) const;

	/**
	 * @brief ノードの値を隣接をたどった距離で割り引き、最も評価の高いノードを選ぶ
	 *
	 * 存在確率による捜索と、未確認度による巡回で、同じ選び方を使い回す。
	 * @param pathDistances ComputePathDistancesで求めた、各ノードまでの距離
	 * @param nodeValue 評価に使うNodeのメンバ（&Node::presenceか&Node::unseen）。どちらの値で選ぶかを呼び出し側で決めるため、メンバへのポインタで受け取る
	 * @param distanceScale 値を割り引く距離の目安。0以下なら距離を考えない
	 * @param minPathDistance 行き先にする最短の距離。これより近いノードは選ばない
	 * @param excludedNodes 行き先に選ばないノードの番号
	 * @return 選んだノードの番号。値があり、歩いて行けて、除外されていないノードが無い場合は-1
	 */
	int FindBestNode(const std::vector<float>& pathDistances, float Node::* nodeValue, float distanceScale, float minPathDistance, const std::vector<int>& excludedNodes) const;

	std::vector<Node> mNodes;						//敵の位置から歩いて行ける場所のノード
	std::vector<Edge> mEdges;						//描画など、隣接関係を1本ずつ列挙したい処理のために重複なしで持つ
	std::vector<std::vector<Neighbor>> mNeighbors;	//ノードごとの隣接一覧。mNodesと同じ番号で引く
	bool mHasPresence = false;						//存在確率を推測中か。プレイヤーを見るまでと、推測できなくなった後はfalse
	std::vector<float> mPresenceScratch;	// 存在確率を広げる前の値のコピー。全隣接の流量を同じ時点の値から求めるために使い、毎回確保し直さないよう持ち続ける

};
