#pragma once

#include <SimpleMath.h>
#include <array>
#include <vector>

/**
 * @brief 水平面（XZ平面）上の凸多角形を扱う、特定のクラスに属さない図形計算の関数群
 *
 * NavMeshの障害物の範囲のように、真上から見た輪郭を2次元の凸多角形として扱う処理で使う。
 * Vector2のxはワールドのX、yはワールドのZを表す。
 * 多角形はすべて、X軸を右、Z軸を上に取ったときの反時計回りで頂点を並べる。辺の外向きの法線や、
 * 「すべての辺の左側にあれば内側」という判定は、この向きを前提にしている。
 */
namespace PolygonMath
{
	/**
	 * @brief 箱の8頂点を水平面へ射影した点から、凸包を反時計回りに組み立てる
	 *
	 * 回転や傾きのある箱では、どの頂点が外周になるかが変わるため、8頂点すべてから外周を求める。
	 * 一直線上にある途中の点は除くので、辺の数は最小になる。
	 * @param points 箱の8頂点を水平面に射影した座標
	 * @return 反時計回りに並んだ凸包の頂点。点が一直線上や1点に集まっている場合は3点未満になる
	 */
	std::vector<DirectX::SimpleMath::Vector2> BuildConvexHull(std::array<DirectX::SimpleMath::Vector2, 8> points);

	/**
	 * @brief 反時計回りの凸多角形の各辺を、外側へ同じ距離だけ平行に移した多角形を求める
	 *
	 * 各頂点を、隣り合う2辺のどちらからもちょうどdistanceだけ離れた点へ動かす（角は面取りしない）。
	 * @param polygon 反時計回りの凸多角形
	 * @param distance 辺を外側へ移す距離
	 * @return 広げた凸多角形。頂点の数と順番はpolygonと同じ
	 */
	std::vector<DirectX::SimpleMath::Vector2> OffsetConvexPolygon(
		const std::vector<DirectX::SimpleMath::Vector2>& polygon, float distance);

	/**
	 * @brief 点が反時計回りの凸多角形の内側にあるか調べる
	 * @param point 調べる点
	 * @param polygon 反時計回りの凸多角形
	 * @return 内側または辺の上にある場合はtrue
	 */
	bool IsPointInConvexPolygon(
		const DirectX::SimpleMath::Vector2& point, const std::vector<DirectX::SimpleMath::Vector2>& polygon);
}
