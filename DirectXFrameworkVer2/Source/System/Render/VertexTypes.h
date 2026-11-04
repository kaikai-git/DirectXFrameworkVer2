#pragma once

#include <SimpleMath.h>
#include <vector>

//2D用の頂点情報定義
struct Vertex2D
{
	DirectX::SimpleMath::Vector3 position;
	DirectX::SimpleMath::Color color;
	DirectX::SimpleMath::Vector2 uv;
};

//3D用の頂点情報定義
struct Vertex3D
{
	DirectX::SimpleMath::Vector3 position;
	DirectX::SimpleMath::Vector3 normal;
	DirectX::SimpleMath::Color color;
	DirectX::SimpleMath::Vector2 uv;
};


static_assert(sizeof(Vertex2D) == sizeof(float) * 9);
static_assert(sizeof(Vertex3D) == sizeof(float) * 12);

/**
 * @brief 中心を原点とする一辺1の白い四角形の頂点を作る
 *
 * 描画時のワールド行列で位置・向き・大きさを与えられるよう、大きさは1にそろえている。
 * 法線を持つ頂点型では、面の向きに合わせて呼び出し側で法線を設定すること。
 *
 * @return 左下・左上・右下・右上の順に並んだ4頂点
 */
template <typename VertexType>
std::vector<VertexType> CreateUnitQuadVertices()
{
	std::vector<VertexType> vertices(4);
	vertices[0].position = DirectX::SimpleMath::Vector3(-0.5f, -0.5f, 0.0f);
	vertices[1].position = DirectX::SimpleMath::Vector3(-0.5f, 0.5f, 0.0f);
	vertices[2].position = DirectX::SimpleMath::Vector3(0.5f, -0.5f, 0.0f);
	vertices[3].position = DirectX::SimpleMath::Vector3(0.5f, 0.5f, 0.0f);
	vertices[0].uv = DirectX::SimpleMath::Vector2(0.0f, 1.0f); // 左下
	vertices[1].uv = DirectX::SimpleMath::Vector2(0.0f, 0.0f); // 左上
	vertices[2].uv = DirectX::SimpleMath::Vector2(1.0f, 1.0f); // 右下
	vertices[3].uv = DirectX::SimpleMath::Vector2(1.0f, 0.0f); // 右上
	for (VertexType& vertex : vertices)
	{
		vertex.color = DirectX::SimpleMath::Color(1.0f, 1.0f, 1.0f, 1.0f);
	}
	return vertices;
}
