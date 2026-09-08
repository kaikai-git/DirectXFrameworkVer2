#include "MeshCollider.h"
#include "MeshRenderer.h"
#include "BoxCollider.h"
#include "StaticMesh.h"
#include "Transform.h"
#include "GameObject.h"
#include "Debugger.h"
#include "DebugDraw.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <numeric>

using namespace DirectX::SimpleMath;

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
	if (compJson.contains("DrawCollider"))
	{
		SetDrawCollider(compJson["DrawCollider"].get<bool>());
	}

	if (compJson.contains("DrawMeshEdges"))
	{
		mDrawMeshEdges = compJson["DrawMeshEdges"].get<bool>();
	}
}

nlohmann::json MeshCollider::SaveComponent()
{
	nlohmann::json compJson;
	compJson["Type"] = componentName;
	compJson["DrawCollider"] = GetDrawCollider();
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
