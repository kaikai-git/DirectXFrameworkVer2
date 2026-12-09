#include "MeshRaycast.h"
#include "Physics/CollisionMath.h"
#include "Physics/MathUtility.h"
#include <DirectXCollision.h>

using namespace DirectX::SimpleMath;

namespace MeshRaycast
{
	/**
	 * @details
	 * - レイをメッシュのローカル空間の線分へ移す。長さや向きの無いレイと、逆行列を作れない配置なら当たらないものとして終了する
	 * - 範囲が渡されていれば、レイの区間が範囲に届かないメッシュを三角形を調べずに除く
	 * - サブセットごと（無ければインデックス全体）に三角形を取り出し、描画しないマテリアルと裏向きの三角形を除いて交差を調べる
	 * - 最も手前の交点の、線分上の比率をワールド空間の距離へ戻して返す
	 */
	bool Raycast(const Physics::Ray& ray, const MeshRaycastInput& input, float& outDistance)
	{
		//失敗時に古い距離を残さないよう、最初に出力を初期化する。
		outDistance = 0.0f;

		if (!input.vertices || !input.indices || input.vertices->empty() || input.indices->empty())
		{
			return false;
		}

		// 頂点を1つずつワールド空間へ移すより、レイの始点と終点の2点をローカル空間へ移す方が計算が少ない。
		// 始点と終点を移すため、線分上の比率tはワールド空間と同じになり、最後にワールド距離へ戻せる。
		// 長さや向きの無いレイと、逆行列を作れない配置は変換できないため当たらないものとする。
		Vector3 localOrigin;
		Vector3 localSegment;
		if (!CollisionMath::TryTransformRayToLocal(ray, input.world, localOrigin, localSegment))
		{
			return false;
		}

		const float localLength = localSegment.Length();
		if (localLength <= MathUtility::ZeroEpsilon)
		{
			return false;
		}
		const Vector3 localDirection = localSegment / localLength;

		if (input.localBounds && input.localBounds->IsValid())
		{
			// メッシュ全体の範囲に届かないレイは、どの三角形にも当たらないため三角形の判定を省く。
			// 始点が範囲の内側にある場合、BoundingBoxは距離0の交差を返すので、部屋の中から壁を選ぶ場合も除かれない。
			DirectX::BoundingBox bounds;
			DirectX::BoundingBox::CreateFromPoints(bounds, input.localBounds->min, input.localBounds->max);
			float boundsDistance = 0.0f;
			if (!bounds.Intersects(localOrigin, localDirection, boundsDistance) || boundsDistance > localLength)
			{
				return false;
			}
		}

		// 負の拡大率を含む配置では、画面上の頂点の並び順が反転し、描画で表として残る面も反転する。
		const bool isMirrored = input.world.Determinant() < 0.0f;

		const std::vector<Vertex3D>& vertices = *input.vertices;
		const std::vector<unsigned int>& indices = *input.indices;
		const Ray localRay(localOrigin, localDirection);

		//レイ区間上の比率。0が始点、1がレイの終点を表す。
		float nearestT = 1.0f;
		bool foundHit = false;

		// indexStartからindexCount個のインデックスを三角形リストとして判定する。
		// サブセットのインデックスはサブセット内の番号なので、vertexBaseを足して頂点配列の番号にする。
		auto testTriangles = [&](std::size_t indexStart, std::size_t indexCount, std::size_t vertexBase)
		{
			// 範囲外を指す壊れたサブセットは、描画でも正しく出ないため判定から外す。
			if (indexStart > indices.size() || indexCount > indices.size() - indexStart)
			{
				return;
			}

			const std::size_t indexEnd = indexStart + indexCount - indexCount % 3;
			for (std::size_t index = indexStart; index < indexEnd; index += 3)
			{
				const std::size_t index0 = vertexBase + indices[index + 0];
				const std::size_t index1 = vertexBase + indices[index + 1];
				const std::size_t index2 = vertexBase + indices[index + 2];
				if (index0 >= vertices.size() || index1 >= vertices.size() || index2 >= vertices.size())
				{
					continue;
				}

				const Vector3& vertex0 = vertices[index0].position;
				const Vector3& vertex1 = vertices[index1].position;
				const Vector3& vertex2 = vertices[index2].position;

				// 描画は左手系で、画面上で時計回りに並ぶ面を表として残す（D3D11の既定）。
				// 左手系の外積は、時計回りに見える面ではカメラ側を向くため、レイの向きとのDotが負なら表が見えている。
				// 線形変換で外積とレイの向きのDotは行列式倍されるだけなので、ローカル空間で判定しても符号は鏡映の有無だけで決まる。
				// Dotが0の面は真横から見ていて画面に映らないため、裏向きと同じく除く。
				float facing = (vertex1 - vertex0).Cross(vertex2 - vertex0).Dot(localDirection);
				if (isMirrored)
				{
					facing = -facing;
				}
				if (facing >= 0.0f)
				{
					continue;
				}

				float localHitDistance = 0.0f;
				if (!localRay.Intersects(vertex0, vertex1, vertex2, localHitDistance))
				{
					continue;
				}

				const float hitT = localHitDistance / localLength;
				//レイ区間外の交点と、すでに見つけた交点より遠い結果は使用しない。
				if (hitT < 0.0f || hitT > nearestT)
				{
					continue;
				}

				nearestT = hitT;
				foundHit = true;
			}
		};

		if (input.subsets && !input.subsets->empty())
		{
			for (const Subset& subset : *input.subsets)
			{
				// 描画で送らないサブセットは画面に見えないため、クリックで当たらないようにする。
				if (!input.skippedMaterialName.empty() && subset.materialName == input.skippedMaterialName)
				{
					continue;
				}
				testTriangles(subset.indexBase, subset.indexNum, subset.vertexBase);
			}
		}
		else
		{
			testTriangles(0, indices.size(), 0);
		}

		if (!foundHit)
		{
			return false;
		}

		// ローカル空間でも線分上の比率tは変わらないため、ワールド距離へ戻せる。
		outDistance = ray.distance * nearestT;
		return true;
	}
}
