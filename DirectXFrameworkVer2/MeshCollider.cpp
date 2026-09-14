#include "MeshCollider.h"
#include "MeshRenderer.h"
#include "BoxCollider.h"
#include "StaticMesh.h"
#include "Transform.h"
#include "GameObject.h"
#include "Debugger.h"
#include "DebugDraw.h"
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <limits>
#include <numeric>

using namespace DirectX::SimpleMath;

namespace
{
	constexpr float CollisionEpsilon = 0.000001f;

	float PointTriangleDistanceSquared(
		const Vector3& point,
		const Vector3& a,
		const Vector3& b,
		const Vector3& c,
		Vector3* outClosestPoint)
	{
		const Vector3 ab = b - a;
		const Vector3 ac = c - a;
		const Vector3 ap = point - a;
		const float d1 = ab.Dot(ap);
		const float d2 = ac.Dot(ap);
		if (d1 <= 0.0f && d2 <= 0.0f)
		{
			if (outClosestPoint) *outClosestPoint = a;
			return (point - a).LengthSquared();
		}

		const Vector3 bp = point - b;
		const float d3 = ab.Dot(bp);
		const float d4 = ac.Dot(bp);
		if (d3 >= 0.0f && d4 <= d3)
		{
			if (outClosestPoint) *outClosestPoint = b;
			return (point - b).LengthSquared();
		}

		const float vc = d1 * d4 - d3 * d2;
		if (vc <= 0.0f && d1 >= 0.0f && d3 <= 0.0f)
		{
			const float v = d1 / (d1 - d3);
			const Vector3 closest = a + ab * v;
			if (outClosestPoint) *outClosestPoint = closest;
			return (point - closest).LengthSquared();
		}

		const Vector3 cp = point - c;
		const float d5 = ab.Dot(cp);
		const float d6 = ac.Dot(cp);
		if (d6 >= 0.0f && d5 <= d6)
		{
			if (outClosestPoint) *outClosestPoint = c;
			return (point - c).LengthSquared();
		}

		const float vb = d5 * d2 - d1 * d6;
		if (vb <= 0.0f && d2 >= 0.0f && d6 <= 0.0f)
		{
			const float w = d2 / (d2 - d6);
			const Vector3 closest = a + ac * w;
			if (outClosestPoint) *outClosestPoint = closest;
			return (point - closest).LengthSquared();
		}

		const float va = d3 * d6 - d5 * d4;
		if (va <= 0.0f && (d4 - d3) >= 0.0f && (d5 - d6) >= 0.0f)
		{
			const Vector3 bc = c - b;
			const float w = (d4 - d3) / ((d4 - d3) + (d5 - d6));
			const Vector3 closest = b + bc * w;
			if (outClosestPoint) *outClosestPoint = closest;
			return (point - closest).LengthSquared();
		}

		const float denominator = 1.0f / (va + vb + vc);
		const float v = vb * denominator;
		const float w = vc * denominator;
		const Vector3 closest = a + ab * v + ac * w;
		if (outClosestPoint) *outClosestPoint = closest;
		return (point - closest).LengthSquared();
	}

	float SegmentSegmentDistanceSquared(
		const Vector3& p1,
		const Vector3& q1,
		const Vector3& p2,
		const Vector3& q2,
		Vector3* outPoint1,
		Vector3* outPoint2)
	{
		const Vector3 d1 = q1 - p1;
		const Vector3 d2 = q2 - p2;
		const Vector3 r = p1 - p2;
		const float a = d1.Dot(d1);
		const float e = d2.Dot(d2);
		const float f = d2.Dot(r);
		float s = 0.0f;
		float t = 0.0f;

		if (a <= CollisionEpsilon && e <= CollisionEpsilon)
		{
			if (outPoint1) *outPoint1 = p1;
			if (outPoint2) *outPoint2 = p2;
			return (p1 - p2).LengthSquared();
		}

		if (a <= CollisionEpsilon)
		{
			t = std::clamp(f / e, 0.0f, 1.0f);
		}
		else
		{
			const float c = d1.Dot(r);
			if (e <= CollisionEpsilon)
			{
				s = std::clamp(-c / a, 0.0f, 1.0f);
			}
			else
			{
				const float b = d1.Dot(d2);
				const float denominator = a * e - b * b;
				if (denominator > CollisionEpsilon)
				{
					s = std::clamp((b * f - c * e) / denominator, 0.0f, 1.0f);
				}
				const float tNumerator = b * s + f;
				if (tNumerator <= 0.0f)
				{
					t = 0.0f;
					s = std::clamp(-c / a, 0.0f, 1.0f);
				}
				else if (tNumerator >= e)
				{
					t = 1.0f;
					s = std::clamp((b - c) / a, 0.0f, 1.0f);
				}
				else
				{
					t = tNumerator / e;
				}
			}
		}

		const Vector3 point1 = p1 + d1 * s;
		const Vector3 point2 = p2 + d2 * t;
		if (outPoint1) *outPoint1 = point1;
		if (outPoint2) *outPoint2 = point2;
		return (point1 - point2).LengthSquared();
	}

	float SegmentTriangleDistanceSquared(
		const Vector3& segmentStart,
		const Vector3& segmentEnd,
		const Vector3& a,
		const Vector3& b,
		const Vector3& c,
		Vector3* outSegmentPoint,
		Vector3* outTrianglePoint)
	{
		float nearestDistance = FLT_MAX;
		Vector3 nearestSegmentPoint = segmentStart;
		Vector3 nearestTrianglePoint = a;
		auto update = [&](float distance, const Vector3& segmentPoint, const Vector3& trianglePoint)
		{
			if (distance < nearestDistance)
			{
				nearestDistance = distance;
				nearestSegmentPoint = segmentPoint;
				nearestTrianglePoint = trianglePoint;
			}
		};

		const Vector3 triangleNormal = (b - a).Cross(c - a);
		const float normalLengthSquared = triangleNormal.LengthSquared();
		if (normalLengthSquared > CollisionEpsilon)
		{
			const float startDistance = triangleNormal.Dot(segmentStart - a);
			const float endDistance = triangleNormal.Dot(segmentEnd - a);
			if ((startDistance <= 0.0f && endDistance >= 0.0f) ||
				(startDistance >= 0.0f && endDistance <= 0.0f))
			{
				const float denominator = startDistance - endDistance;
				const float t = std::fabs(denominator) > CollisionEpsilon
					? std::clamp(startDistance / denominator, 0.0f, 1.0f)
					: 0.0f;
				const Vector3 point = Vector3::Lerp(segmentStart, segmentEnd, t);
				const Vector3 c0 = (b - a).Cross(point - a);
				const Vector3 c1 = (c - b).Cross(point - b);
				const Vector3 c2 = (a - c).Cross(point - c);
				if (c0.Dot(triangleNormal) >= -CollisionEpsilon &&
					c1.Dot(triangleNormal) >= -CollisionEpsilon &&
					c2.Dot(triangleNormal) >= -CollisionEpsilon)
				{
					if (outSegmentPoint) *outSegmentPoint = point;
					if (outTrianglePoint) *outTrianglePoint = point;
					return 0.0f;
				}
			}
		}

		Vector3 trianglePoint;
		const float startDistance = PointTriangleDistanceSquared(segmentStart, a, b, c, &trianglePoint);
		update(startDistance, segmentStart, trianglePoint);
		const float endDistance = PointTriangleDistanceSquared(segmentEnd, a, b, c, &trianglePoint);
		update(endDistance, segmentEnd, trianglePoint);

		const Vector3 triangleEdges[][2] = { {a, b}, {b, c}, {c, a} };
		for (const auto& edge : triangleEdges)
		{
			Vector3 segmentPoint;
			Vector3 edgePoint;
			update(
				SegmentSegmentDistanceSquared(segmentStart, segmentEnd, edge[0], edge[1], &segmentPoint, &edgePoint),
				segmentPoint,
				edgePoint);
		}

		if (outSegmentPoint) *outSegmentPoint = nearestSegmentPoint;
		if (outTrianglePoint) *outTrianglePoint = nearestTrianglePoint;
		return nearestDistance;
	}

	bool OverlapsAABB(
		const Vector3& minA,
		const Vector3& maxA,
		const Vector3& minB,
		const Vector3& maxB)
	{
		return minA.x <= maxB.x && maxA.x >= minB.x &&
			minA.y <= maxB.y && maxA.y >= minB.y &&
			minA.z <= maxB.z && maxA.z >= minB.z;
	}
}

MeshCollider::MeshCollider(GameObject* owner, const int& updateOrder)
	: Collider(owner, updateOrder)
{
	componentName = "MeshCollider";
}

void MeshCollider::Start()
{
	//MeshRendererのモデルから三角形とBVHを作成する。
	BuildCollisionMesh();
}

void MeshCollider::Update(float deltaTime)
{
	/*if (!mOwner)
	{
		return;
	}*/

	//MeshRenderer* meshRenderer = mOwner->GetComponent<MeshRenderer>();
	//const std::shared_ptr<StaticMesh> currentMesh = meshRenderer
	//	? meshRenderer->GetStaticMesh()
	//	: nullptr;

	//// GUIなどから描画モデルが変更された場合は、当たり判定も作り直す。
	//if (currentMesh.get() != mMesh.get())
	//{
	//	BuildCollisionMesh();
	//}
}

void MeshCollider::DrawDebug(Renderer* renderer)
{
	//デバッグ描画が無効、またはコライダーが未生成なら何も描画しない。
	if (!renderer || !isDrawDebug || !isEnabled ||
		!Debugger::GetInstance().isDebug || !mHasCollisionMesh  || !transform)
	{
		std::cerr << "MeshCollider:Cant Draw" << std::endl;
		return;
	}

	

	const Matrix& world = transform->GetWorldMatrix();
	const Vector3 boundsCenter = (mLocalBoundsMin + mLocalBoundsMax) * 0.5f;
	const Vector3 boundsSize = mLocalBoundsMax - mLocalBoundsMin;

	//BVHのルートノードに相当する、コライダー全体のAABBを描画する。
	DebugDraw::AddBox(boundsCenter, boundsSize, world, Vector3(1.0f, 0.5f, 0.0f));

	if (!mDrawMeshEdges || !mMesh)
	{
		return;
	}

	const auto& vertices = mMesh->GetVertices();
	const Vector3 edgeColor(1.0f, 0.8f, 0.0f);

	// MeshColliderに登録されているすべての三角形の辺を描画する。
	for (const CollisionTriangle& triangle : mTriangles)
	{
		const Vector3 vertex0 = Vector3::Transform(vertices[triangle.indices[0]].position, world);
		const Vector3 vertex1 = Vector3::Transform(vertices[triangle.indices[1]].position, world);
		const Vector3 vertex2 = Vector3::Transform(vertices[triangle.indices[2]].position, world);

		DebugDraw::AddLine({ vertex0, vertex1, edgeColor });
		DebugDraw::AddLine({ vertex1, vertex2, edgeColor });
		DebugDraw::AddLine({ vertex2, vertex0, edgeColor });
	}
}


bool MeshCollider::Raycast(const Physics::Ray& ray, float& outDistance) const
{
	//失敗時に古い距離を残さないよう、最初に出力を初期化する。
	outDistance = 0.0f;

	if (!mHasCollisionMesh || !mMesh || mBVHNodes.empty() || !mOwner ||
		ray.distance <= 0.0f || ray.direction.LengthSquared() <= 0.000001f)
	{
		return false;
	}

	Transform* transform = mOwner->GetComponent<Transform>();
	if (!transform)
	{
		return false;
	}

	const Matrix& world = transform->GetWorldMatrix();
	//逆行列を作れないTransformでは、レイをローカル空間へ変換できない。
	if (std::fabs(world.Determinant()) <= 0.000001f)
	{
		return false;
	}

	Vector3 worldDirection = ray.direction;
	worldDirection.Normalize();

	// ワールド空間のレイ区間をローカル空間へ移し、StaticMeshの頂点と判定する。
	const Matrix inverseWorld = world.Invert();
	const Vector3 localRayOrigin = Vector3::Transform(ray.origin, inverseWorld);
	const Vector3 worldRayEnd = ray.origin + worldDirection * ray.distance;
	const Vector3 localRayEnd = Vector3::Transform(worldRayEnd, inverseWorld);
	const Vector3 localRaySegment = localRayEnd - localRayOrigin;
	const float localRayLength = localRaySegment.Length();

	if (localRayLength <= 0.000001f)
	{
		return false;
	}

	const Vector3 localRayDirection = localRaySegment / localRayLength;
	const Ray localRay(localRayOrigin, localRayDirection);
	const auto& vertices = mMesh->GetVertices();

	//レイ区間上の比率。0が始点、1がレイの終点を表す。
	float nearestT = 1.0f;
	bool foundHit = false;

	//再帰呼び出しを避け、スタックを使ってBVHのルートから探索する。
	std::vector<int> nodeStack;
	nodeStack.reserve(64);
	nodeStack.push_back(0);

	while (!nodeStack.empty())
	{
		const int nodeIndex = nodeStack.back();
		nodeStack.pop_back();

		const BVHNode& node = mBVHNodes[nodeIndex];
		//ノードのAABBに当たらなければ、その配下の三角形をまとめて除外する。
		if (!IntersectsBounds(
			localRayOrigin,
			localRaySegment,
			node.boundsMin,
			node.boundsMax,
			nearestT))
		{
			continue;
		}

		if (!node.IsLeaf())
		{
			//親ノードは三角形を直接持たないため、左右の子ノードを調べる。
			if (node.leftChild >= 0)
			{
				nodeStack.push_back(node.leftChild);
			}
			if (node.rightChild >= 0)
			{
				nodeStack.push_back(node.rightChild);
			}
			continue;
		}

		const std::size_t triangleEnd = node.firstTriangle + node.triangleCount;
		//末端ノードに含まれる三角形だけを正確に判定する。
		for (std::size_t orderIndex = node.firstTriangle;
			orderIndex < triangleEnd;
			++orderIndex)
		{
			const CollisionTriangle& triangle = mTriangles[mTriangleOrder[orderIndex]];
			float localHitDistance = 0.0f;

			if (!localRay.Intersects(
				vertices[triangle.indices[0]].position,
				vertices[triangle.indices[1]].position,
				vertices[triangle.indices[2]].position,
				localHitDistance))
			{
				continue;
			}

			const float hitT = localHitDistance / localRayLength;
			//レイ区間外の交点と、すでに見つけた交点より遠い結果は使用しない。
			if (hitT < 0.0f || hitT > nearestT)
			{
				continue;
			}

			nearestT = hitT;
			foundHit = true;
		}
	}

	if (!foundHit)
	{
		return false;
	}

	// ローカル空間でも線分上の比率tは変わらないため、ワールド距離へ戻せる。
	outDistance = ray.distance * nearestT;
	return true;
}

bool MeshCollider::IntersectsBox(const BoxCollider& boxCollider, const Matrix& boxWorldMatrix) const
{
	if (!mHasCollisionMesh || !mMesh || mBVHNodes.empty() || !transform)
	{
		return false;
	}

	const Matrix& meshWorldMatrix = transform->GetWorldMatrix();
	if (std::fabs(meshWorldMatrix.Determinant()) <= 0.000001f)
	{
		return false;
	}

	//BoxをMeshColliderのローカル空間へ移し、BVHと三角形を同じ座標系で判定する
	const Vector3 boxHalfSize = boxCollider.GetSize() * 0.5f;
	DirectX::BoundingOrientedBox localBox(
		DirectX::XMFLOAT3(boxCollider.GetCenter().x, boxCollider.GetCenter().y, boxCollider.GetCenter().z),
		DirectX::XMFLOAT3(std::fabs(boxHalfSize.x), std::fabs(boxHalfSize.y), std::fabs(boxHalfSize.z)),
		DirectX::XMFLOAT4(0.0f, 0.0f, 0.0f, 1.0f));
	DirectX::BoundingOrientedBox boxInMeshSpace;
	localBox.Transform(boxInMeshSpace, boxWorldMatrix * meshWorldMatrix.Invert());

	const auto& vertices = mMesh->GetVertices();
	std::vector<int> nodeStack;
	nodeStack.reserve(64);
	nodeStack.push_back(0);

	while (!nodeStack.empty())
	{
		const int nodeIndex = nodeStack.back();
		nodeStack.pop_back();
		const BVHNode& node = mBVHNodes[nodeIndex];
		const Vector3 nodeCenter = (node.boundsMin + node.boundsMax) * 0.5f;
		const Vector3 nodeExtents = (node.boundsMax - node.boundsMin) * 0.5f;
		const DirectX::BoundingBox nodeBounds(
			DirectX::XMFLOAT3(nodeCenter.x, nodeCenter.y, nodeCenter.z),
			DirectX::XMFLOAT3(nodeExtents.x, nodeExtents.y, nodeExtents.z));

		//BoxがBVHノードへ届かなければ、その配下の三角形をまとめて除外する
		if (!boxInMeshSpace.Intersects(nodeBounds))
		{
			continue;
		}

		if (!node.IsLeaf())
		{
			if (node.leftChild >= 0)
			{
				nodeStack.push_back(node.leftChild);
			}
			if (node.rightChild >= 0)
			{
				nodeStack.push_back(node.rightChild);
			}
			continue;
		}

		const std::size_t triangleEnd = node.firstTriangle + node.triangleCount;
		for (std::size_t orderIndex = node.firstTriangle; orderIndex < triangleEnd; ++orderIndex)
		{
			const CollisionTriangle& triangle = mTriangles[mTriangleOrder[orderIndex]];
			const Vector3& vertex0 = vertices[triangle.indices[0]].position;
			const Vector3& vertex1 = vertices[triangle.indices[1]].position;
			const Vector3& vertex2 = vertices[triangle.indices[2]].position;
			if (boxInMeshSpace.Intersects(
				DirectX::XMLoadFloat3(&vertex0),
				DirectX::XMLoadFloat3(&vertex1),
				DirectX::XMLoadFloat3(&vertex2)))
			{
				return true;
			}
		}
	}

	return false;
}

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
bool MeshCollider::IntersectsCapsule(
	const Vector3& capsuleBottom,
	const Vector3& capsuleTop,
	float capsuleRadius,
	Vector3* outNormal,
	Vector3* outPosition,
	float* outDepth) const
{
	if (outDepth)
	{
		*outDepth = 0.0f;
	}
	if (!mHasCollisionMesh || !mMesh || mBVHNodes.empty() || !mOwner || capsuleRadius < 0.0f)
	{
		return false;
	}

	Transform* meshTransform = transform ? transform : mOwner->GetComponent<Transform>();
	if (!meshTransform)
	{
		return false;
	}

	const Matrix& meshWorld = meshTransform->GetWorldMatrix();
	if (std::fabs(meshWorld.Determinant()) <= CollisionEpsilon)
	{
		return false;
	}

	// 非等方スケールを含むTransformでは、最小軸の倍率で半径をローカルへ
	// 変換する。保守的な値を使うことで細い面をすり抜けないようにする。
	const float scaleX = Vector3(meshWorld._11, meshWorld._12, meshWorld._13).Length();
	const float scaleY = Vector3(meshWorld._21, meshWorld._22, meshWorld._23).Length();
	const float scaleZ = Vector3(meshWorld._31, meshWorld._32, meshWorld._33).Length();
	const float minimumScale = (std::min)(scaleX, (std::min)(scaleY, scaleZ));
	if (minimumScale <= CollisionEpsilon)
	{
		return false;
	}

	const Matrix inverseWorld = meshWorld.Invert();
	const Vector3 localBottom = Vector3::Transform(capsuleBottom, inverseWorld);
	const Vector3 localTop = Vector3::Transform(capsuleTop, inverseWorld);
	const float localRadius = capsuleRadius / minimumScale;
	const Vector3 localRadiusVector(localRadius, localRadius, localRadius);
	const Vector3 capsuleBoundsMin = Vector3::Min(localBottom, localTop) - localRadiusVector;
	const Vector3 capsuleBoundsMax = Vector3::Max(localBottom, localTop) + localRadiusVector;

	const auto& vertices = mMesh->GetVertices();
	float nearestDistance = FLT_MAX;
	Vector3 nearestSegmentPoint = localBottom;
	Vector3 nearestTrianglePoint = localBottom;
	Vector3 nearestTriangleNormal = Vector3::Up;
	bool foundHit = false;
	std::vector<int> nodeStack;
	nodeStack.reserve(64);
	nodeStack.push_back(0);

	while (!nodeStack.empty())
	{
		const int nodeIndex = nodeStack.back();
		nodeStack.pop_back();
		const BVHNode& node = mBVHNodes[nodeIndex];
		if (!OverlapsAABB(capsuleBoundsMin, capsuleBoundsMax, node.boundsMin, node.boundsMax))
		{
			continue;
		}

		if (!node.IsLeaf())
		{
			if (node.leftChild >= 0) nodeStack.push_back(node.leftChild);
			if (node.rightChild >= 0) nodeStack.push_back(node.rightChild);
			continue;
		}

		const std::size_t triangleEnd = node.firstTriangle + node.triangleCount;
		for (std::size_t orderIndex = node.firstTriangle; orderIndex < triangleEnd; ++orderIndex)
		{
			const CollisionTriangle& triangle = mTriangles[mTriangleOrder[orderIndex]];
			const Vector3& vertex0 = vertices[triangle.indices[0]].position;
			const Vector3& vertex1 = vertices[triangle.indices[1]].position;
			const Vector3& vertex2 = vertices[triangle.indices[2]].position;
			if (!OverlapsAABB(capsuleBoundsMin, capsuleBoundsMax, triangle.boundsMin - localRadiusVector, triangle.boundsMax + localRadiusVector))
			{
				continue;
			}

			Vector3 segmentPoint;
			Vector3 trianglePoint;
			const float distance = SegmentTriangleDistanceSquared(
				localBottom, localTop, vertex0, vertex1, vertex2, &segmentPoint, &trianglePoint);
			if (distance > localRadius * localRadius || distance >= nearestDistance)
			{
				continue;
			}

			nearestDistance = distance;
			nearestSegmentPoint = segmentPoint;
			nearestTrianglePoint = trianglePoint;
			nearestTriangleNormal = (vertex1 - vertex0).Cross(vertex2 - vertex0);
			foundHit = true;
		}
	}

	if (!foundHit)
	{
		return false;
	}
	if (outDepth)
	{
		// 最近接距離はMeshのローカル空間で求めているため、
		// 半径を保守的に変換した倍率でワールド距離へ戻す。
		*outDepth = (std::max)(capsuleRadius - nearestDistance * minimumScale, 0.0f);
	}

	if (outPosition)
	{
		*outPosition = Vector3::Transform(nearestTrianglePoint, meshWorld);
	}
	if (outNormal)
	{
		Vector3 localNormal = nearestSegmentPoint - nearestTrianglePoint;
		if (localNormal.LengthSquared() <= CollisionEpsilon)
		{
			localNormal = nearestTriangleNormal;
		}
		Vector3 worldNormal = Vector3::TransformNormal(localNormal, meshWorld);
		if (worldNormal.LengthSquared() <= CollisionEpsilon)
		{
			worldNormal = Vector3::Up;
		}
		worldNormal.Normalize();
		*outNormal = worldNormal;
	}

	return true;
}

bool MeshCollider::BuildCollisionMesh()
{
	//再構築前に以前のメッシュ、三角形、BVHを破棄する。
	mMesh.reset();
	mTriangles.clear();
	mTriangleOrder.clear();
	mBVHNodes.clear();
	mHasCollisionMesh = false;

	if (!mOwner)
	{
		return false;
	}

	//同じGameObjectのTransformとMeshRendererを生成元として使用する。
	transform = mOwner->GetComponent<Transform>();
	MeshRenderer* meshRenderer = mOwner->GetComponent<MeshRenderer>();
	if (!meshRenderer)
	{
		return false;
	}

	mMesh = meshRenderer->GetStaticMesh();
	if (!mMesh)
	{
		return false;
	}

	const auto& vertices = mMesh->GetVertices();
	const auto& indices = mMesh->GetIndices();
	const auto& subsets = mMesh->GetSubsets();
	if (vertices.empty() || indices.empty())
	{
		return false;
	}

	//3頂点を検証し、BVH構築に必要な範囲と中心を計算して登録する。
	auto appendTriangle = [&](unsigned int index0, unsigned int index1, unsigned int index2)
	{
		if (index0 >= vertices.size() ||
			index1 >= vertices.size() ||
			index2 >= vertices.size())
		{
			return false;
		}

		const Vector3& vertex0 = vertices[index0].position;
		const Vector3& vertex1 = vertices[index1].position;
		const Vector3& vertex2 = vertices[index2].position;

		// 面積を持たない三角形はレイ判定に使用しない。
		if ((vertex1 - vertex0).Cross(vertex2 - vertex0).LengthSquared() <= 0.000001f)
		{
			return true;
		}

		CollisionTriangle triangle{};
		triangle.indices[0] = index0;
		triangle.indices[1] = index1;
		triangle.indices[2] = index2;
		triangle.boundsMin = Vector3::Min(vertex0, Vector3::Min(vertex1, vertex2));
		triangle.boundsMax = Vector3::Max(vertex0, Vector3::Max(vertex1, vertex2));
		triangle.center = (triangle.boundsMin + triangle.boundsMax) * 0.5f;
		mTriangles.emplace_back(triangle);
		return true;
	};

	if (!subsets.empty())
	{
		//サブセットのインデックスはローカル番号なので、vertexBaseを加算する。
		for (const SUBSET& subset : subsets)
		{
			if (subset.indexNum % 3 != 0 ||
				subset.indexBase > indices.size() ||
				subset.indexNum > indices.size() - subset.indexBase)
			{
				return false;
			}

			const std::size_t indexEnd =
				static_cast<std::size_t>(subset.indexBase) + subset.indexNum;
			for (std::size_t index = subset.indexBase; index < indexEnd; index += 3)
			{
				if (!appendTriangle(
					subset.vertexBase + indices[index + 0],
					subset.vertexBase + indices[index + 1],
					subset.vertexBase + indices[index + 2]))
				{
					return false;
				}
			}
		}
	}
	else
	{
		//サブセットがない場合は、インデックス配列全体を三角形として扱う。
		if (indices.size() % 3 != 0)
		{
			return false;
		}

		for (std::size_t index = 0; index < indices.size(); index += 3)
		{
			if (!appendTriangle(indices[index], indices[index + 1], indices[index + 2]))
			{
				return false;
			}
		}
	}

	if (mTriangles.empty())
	{
		return false;
	}

	//三角形本体を並べ替えず、インデックス配列だけをBVH用に並べ替える。
	mTriangleOrder.resize(mTriangles.size());
	std::iota(mTriangleOrder.begin(), mTriangleOrder.end(), std::size_t{ 0 });
	mBVHNodes.reserve(mTriangles.size());
	//全三角形を含むルートノードからBVHを構築する。
	BuildBVHNode(0, mTriangleOrder.size());

	//ルートノードの範囲をコライダー全体のデバッグ表示に使用する。
	mLocalBoundsMin = mBVHNodes.front().boundsMin;
	mLocalBoundsMax = mBVHNodes.front().boundsMax;
	mHasCollisionMesh = true;
	return true;
}

int MeshCollider::BuildBVHNode(std::size_t firstTriangle, std::size_t triangleCount)
{
	//新しいノードを配列の末尾へ追加し、そのインデックスを親ノードへ返す。
	const int nodeIndex = static_cast<int>(mBVHNodes.size());
	mBVHNodes.emplace_back();

	const CollisionTriangle& first = mTriangles[mTriangleOrder[firstTriangle]];
	//最初の三角形を初期値として、ノード全体の範囲を計算する。
	Vector3 boundsMin = first.boundsMin;
	Vector3 boundsMax = first.boundsMax;
	Vector3 centerMin = first.center;
	Vector3 centerMax = first.center;

	const std::size_t triangleEnd = firstTriangle + triangleCount;
	for (std::size_t orderIndex = firstTriangle + 1;
		orderIndex < triangleEnd;
		++orderIndex)
	{
		const CollisionTriangle& triangle = mTriangles[mTriangleOrder[orderIndex]];
		boundsMin = Vector3::Min(boundsMin, triangle.boundsMin);
		boundsMax = Vector3::Max(boundsMax, triangle.boundsMax);
		centerMin = Vector3::Min(centerMin, triangle.center);
		centerMax = Vector3::Max(centerMax, triangle.center);
	}

	mBVHNodes[nodeIndex].boundsMin = boundsMin;
	mBVHNodes[nodeIndex].boundsMax = boundsMax;
	mBVHNodes[nodeIndex].firstTriangle = firstTriangle;
	mBVHNodes[nodeIndex].triangleCount = triangleCount;

	//十分に三角形が少なければ、これ以上分割せず末端ノードにする。
	if (triangleCount <= MaxLeafTriangleCount)
	{
		return nodeIndex;
	}

	//三角形中心の広がりが最も大きい軸を分割軸として選ぶ。
	const Vector3 centerExtent = centerMax - centerMin;
	int splitAxis = 0;
	if (centerExtent.y > centerExtent.x && centerExtent.y >= centerExtent.z)
	{
		splitAxis = 1;
	}
	else if (centerExtent.z > centerExtent.x && centerExtent.z > centerExtent.y)
	{
		splitAxis = 2;
	}

	const float splitExtent = splitAxis == 0
		? centerExtent.x
		: (splitAxis == 1 ? centerExtent.y : centerExtent.z);
	if (splitExtent <= 0.000001f)
	{
		return nodeIndex;
	}

	const std::size_t middle = firstTriangle + triangleCount / 2;
	auto getAxisValue = [&](std::size_t triangleIndex)
	{
		const Vector3& triangleCenter = mTriangles[triangleIndex].center;
		return splitAxis == 0
			? triangleCenter.x
			: (splitAxis == 1 ? triangleCenter.y : triangleCenter.z);
	};

	//分割軸上の中央値を境界として、三角形を左右のグループに分ける。
	std::nth_element(
		mTriangleOrder.begin() + firstTriangle,
		mTriangleOrder.begin() + middle,
		mTriangleOrder.begin() + triangleEnd,
		[&](std::size_t leftTriangle, std::size_t rightTriangle)
		{
			return getAxisValue(leftTriangle) < getAxisValue(rightTriangle);
		});

	//左右の範囲から子ノードを再帰的に作成する。
	const int leftChild = BuildBVHNode(firstTriangle, middle - firstTriangle);
	const int rightChild = BuildBVHNode(middle, triangleEnd - middle);
	mBVHNodes[nodeIndex].leftChild = leftChild;
	mBVHNodes[nodeIndex].rightChild = rightChild;
	mBVHNodes[nodeIndex].triangleCount = 0;
	return nodeIndex;
}

bool MeshCollider::IntersectsBounds(
	const Vector3& rayOrigin,
	const Vector3& rayDirection,
	const Vector3& boundsMin,
	const Vector3& boundsMax,
	float maxT)
{
	//レイ区間上でAABB内部に入る時刻と、外へ出る時刻を管理する。
	float tMin = 0.0f;
	float tMax = maxT;

	//X、Y、Zの各軸について、レイがAABB内に存在する区間を狭める。
	auto updateInterval = [&](float origin, float direction, float slabMin, float slabMax)
	{
		if (std::fabs(direction) <= 0.000001f)
		{
			return origin >= slabMin && origin <= slabMax;
		}

		const float inverseDirection = 1.0f / direction;
		const float firstT = (slabMin - origin) * inverseDirection;
		const float secondT = (slabMax - origin) * inverseDirection;
		tMin = (std::max)(tMin, (std::min)(firstT, secondT));
		tMax = (std::min)(tMax, (std::max)(firstT, secondT));
		return tMin <= tMax;
	};

	return updateInterval(rayOrigin.x, rayDirection.x, boundsMin.x, boundsMax.x) &&
		updateInterval(rayOrigin.y, rayDirection.y, boundsMin.y, boundsMax.y) &&
		updateInterval(rayOrigin.z, rayDirection.z, boundsMin.z, boundsMax.z);
}

void MeshCollider::LoadComponent(const nlohmann::json& compJson)
{
	Collider::LoadComponent(compJson);

	if (compJson.contains("DrawMeshEdges"))
	{
		mDrawMeshEdges = compJson["DrawMeshEdges"].get<bool>();
	}
}

nlohmann::json MeshCollider::SaveComponent()
{
	nlohmann::json compJson = Collider::SaveComponent();
	compJson["DrawMeshEdges"] = mDrawMeshEdges;
	return compJson;
}

void MeshCollider::DebugComponent()
{
	bool drawCollider = GetDrawCollider();
	if (ImGui::Checkbox("Draw Collider##MeshCollider", &drawCollider))
	{
		SetDrawCollider(drawCollider);
	}

	ImGui::Checkbox("Draw Mesh Edges##MeshCollider", &mDrawMeshEdges);
	ImGui::Text("Collision triangles: %zu", mTriangles.size());
	ImGui::Text("BVH nodes: %zu", mBVHNodes.size());

	if (ImGui::Button("Rebuild MeshCollider"))
	{
		BuildCollisionMesh();
	}
}
