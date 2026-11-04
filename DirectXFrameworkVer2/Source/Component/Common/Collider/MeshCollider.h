#pragma once
#include "Collider.h"
#include <cstddef>
#include <memory>
#include <vector>

class StaticMesh;
class BoxCollider;

/**
 * @brief StaticMeshの三角形を使ってレイとの当たり判定を行うコライダー
 *
 * 同じGameObjectのMeshRendererからStaticMeshを取得し、モデルを構成する
 * 全三角形を当たり判定に使用する。多数の三角形を毎回すべて調べずに済むよう、
 * 三角形群をAABBで階層化したBVHを構築してレイ判定を高速化する。
 */
class MeshCollider : public Collider
{
	DECLARE_COMPONENT(MeshCollider)


private:

	//当たり判定用三角形
	struct CollisionTriangle
	{
		unsigned int indices[3]{};					//三角形を構成する3頂点の番号
		DirectX::SimpleMath::Vector3 boundsMin;		//三角形を囲むAABBの最小座標
		DirectX::SimpleMath::Vector3 boundsMax;		//三角形を囲むAABBの最大座標
		DirectX::SimpleMath::Vector3 center;		//三角形のAABBの中心 BVHを左右に分割するときに使用
	};

	//BVH（Bounding Volume Hierarchy）:三角形を階層的なBoxにまとめた構造
	struct BVHNode
	{
		DirectX::SimpleMath::Vector3 boundsMin;		//このノードに含まれる三角形を囲むAABBの最小座標
		DirectX::SimpleMath::Vector3 boundsMax;		//このノードに含まれる三角形を囲むAABBの最大座標
		std::size_t firstTriangle = 0;				//mTriangleOrder内で、このノードが担当する三角形の開始位置
		std::size_t triangleCount = 0;				//このノードが直接持つ三角形の数
		int leftChild = -1;							//左側の子ノードを指すmBVHNodes内のインデックス
		int rightChild = -1;						//右側の子ノードを指すmBVHNodes内のインデックス
		bool IsLeaf() const { return leftChild < 0 && rightChild < 0; }	  //子ノードを持たない末端ノードか調べる
	};

	std::shared_ptr<const StaticMesh> mMesh;		//当たり判定の生成元となるStaticMesh
	std::vector<CollisionTriangle> mTriangles;		//StaticMeshから作成した有効な三角形一覧
	std::vector<std::size_t> mTriangleOrder;		//BVH内で使用する三角形の並び順
	std::vector<BVHNode> mBVHNodes;					//BVHを構成する全ノード

	DirectX::SimpleMath::Vector3 mLocalBoundsMin;	//コライダー全体を囲むローカルAABBの最小座標
	DirectX::SimpleMath::Vector3 mLocalBoundsMax;	//コライダー全体を囲むローカルAABBの最大座標
	bool mHasCollisionMesh = false;					//有効な当たり判定データを構築できたか
	bool mDrawMeshEdges = false;					//全三角形の辺をデバッグ表示するか

	static constexpr std::size_t MaxLeafTriangleCount = 8;	//BVHの末端ノード1個に格納する三角形数の上限

	bool BuildCollisionMesh();						//StaticMeshから三角形を収集し、レイ判定用BVHを構築する

	int BuildBVHNode(std::size_t firstTriangle, std::size_t triangleCount);	//指定範囲の三角形を囲むBVHノードを再帰的に構築する


	//レイ区間とAABBが交差するかをスラブ法で判定する
	static bool IntersectsBounds(
		const DirectX::SimpleMath::Vector3& rayOrigin,
		const DirectX::SimpleMath::Vector3& rayDirection,
		const DirectX::SimpleMath::Vector3& boundsMin,
		const DirectX::SimpleMath::Vector3& boundsMax,
		float maxT);

	template <typename NodeFilter, typename TriangleVisitor>
	void TraverseBVH(NodeFilter shouldVisitNode, TriangleVisitor visitTriangle) const;	//判定が必要な三角形をBVHから順に処理する
public:
	MeshCollider(GameObject* owner, const int& updateOrder = 1);
	void StartRuntime()override;										//当たり判定用データを初期構築する
	void StartEditor() override;
	/**
	 * @brief Edit中のモデル変更に合わせて当たり判定形状を更新する
	 * @param deltaTime 前フレームからの経過時間
	 */
	void UpdateEditor(float deltaTime) override;
	void DrawDebug(Renderer* renderer)override;				//AABBと三角形の辺を描画する
	ColliderShape GetShape() const override { return ColliderShape::Mesh; }
	bool Raycast(const Physics::Ray& ray, float& outDistance)const override;	//レイと最も近い三角形の距離を返す
	bool IntersectsBox(const BoxCollider& boxCollider, const DirectX::SimpleMath::Matrix& boxWorldMatrix) const; //指定姿勢のBoxColliderとメッシュ三角形が重なるか調べる
	/**
	 * @brief カプセルとメッシュ三角形の重なりを調べる
	 * @param capsuleBottom カプセル中心線の下端
	 * @param capsuleTop カプセル中心線の上端
	 * @param capsuleRadius カプセルの半径
	 * @param outNormal カプセルを分離する法線の出力先
	 * @param outPosition 最も近い接触位置の出力先
	 * @param outDepth 重なりを解消するための近似深さの出力先
	 * @return カプセルとメッシュが重なっている場合はtrue
	 */
	bool IntersectsCapsule(
		const DirectX::SimpleMath::Vector3& capsuleBottom,
		const DirectX::SimpleMath::Vector3& capsuleTop,
		float capsuleRadius,
		DirectX::SimpleMath::Vector3* outNormal = nullptr,
		DirectX::SimpleMath::Vector3* outPosition = nullptr,
		float* outDepth = nullptr) const;
	void DebugComponent()override;

};
