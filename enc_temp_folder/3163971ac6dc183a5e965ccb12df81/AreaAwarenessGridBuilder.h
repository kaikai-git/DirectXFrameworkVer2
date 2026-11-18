#pragma once
#include <SimpleMath.h>
#include <cstddef>
#include <iterator>

class AreaAwarenessMap;

/**
 * @brief NavMeshからグリッドを構築した結果
 */
enum class AreaGridState
{
	NotBuilt,			//まだ構築していない
	NavMeshNotReady,	//NavMeshが読み込まれていないため構築できなかった
	NoNodes,			//開始位置の近くにNavMeshが無く、ノードを1つも置けなかった
	NodeLimitReached,	//ノード数の上限に達したため、歩いて行ける範囲の途中までしか広げられなかった
	Built,				//歩いて行ける範囲全体に広げられた
	Count
};

// Inspectorに表示するAreaGridStateの名前。AreaGridStateの並び順と一致させる。
inline constexpr const char* AreaGridStateNames[] =
{
	"Not Built",
	"NavMesh Not Ready",
	"No Nodes",
	"Node Limit Reached",
	"Built"
};

// 状態を追加して名前を書き忘れると、Inspectorの表示と値がずれるため、要素数をそろえる。
static_assert(std::size(AreaGridStateNames) == static_cast<std::size_t>(AreaGridState::Count));

/**
 * @brief NavMesh上に一定間隔でノードを置き、AreaAwarenessMapを組み立てる
 * 覚えておくべき変数が無いためnamespaceにしてる
 */
namespace AreaAwarenessGridBuilder
{
	// 1回の構築で置けるノード数の上限。
	// 屋外の地面のように広いNavMeshへつながっていた場合や、間隔を細かくしすぎた場合に、Editorが止まるほど構築が長引かないようにする。
	inline constexpr int MaxNodeCount = 2000;

	/**
	 * @brief 開始位置から8方向の隣接をたどってNavMesh上にノードを広げ、歩いて行ける範囲だけのグリッドを作る
	 *
	 * 格子1つにつき、その格子の範囲内で格子の中心に最も近いNavMesh上の点へノードを1つ置く。
	 * 隣の格子のノードへNavMesh上を直接移動できる場合だけ隣接させ、隣接できたノードからさらに広げる。
	 * そのため、壁の向こうの閉じた区画や机の上の小島、屋外の地面など、開始位置から歩いて行けない場所にはノードを置かない。
	 * 一階建てを前提とし、格子1つに置くノードは1つだけにする。
	 * @param nodeSpacing ノードの間隔（ワールド単位）
	 * @param startPosition 広げ始める位置。敵の位置を渡す
	 * @param outMap 作成したグリッドの格納先。以前の内容は消す
	 * @return 構築結果。NotBuiltは返さない
	 */
	AreaGridState Build(float nodeSpacing, const DirectX::SimpleMath::Vector3& startPosition, AreaAwarenessMap& outMap);

	/**
	 * @brief 指定した位置に対応するノードとして、壁を挟まずにその位置まで歩いて行ける最寄りのノードを探す
	 *
	 * 単純に最も近いノードを選ぶと、薄い壁のすぐそばでは壁の反対側の部屋のノードが選ばれることがある。
	 * プレイヤーの位置をそのノードとして扱うと、存在確率が壁の向こうから広がってしまうため、NavMesh上で直接移動できるノードに限る。
	 * Buildと同じく一階建てを前提とし、位置の真下の床をNavMesh上の位置とする。
	 * @param map 探すグリッド
	 * @param nodeSpacing グリッドを作ったときのノード間隔
	 * @param position 探す基準のワールド座標。プレイヤーの体の中心のように床より上の座標でもよい
	 * @return 対応するノードの番号。近くにNavMeshが無い場合や、近くのどのノードからも直接移動できない場合は-1
	 */
	int FindNodeForPosition(const AreaAwarenessMap& map, float nodeSpacing, const DirectX::SimpleMath::Vector3& position);
}
