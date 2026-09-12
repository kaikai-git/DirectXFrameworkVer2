#pragma once

#include <SimpleMath.h>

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
