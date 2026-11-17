#pragma once
#include "VertexBuffer.h"
#include "IndexBuffer.h"
#include "Shader.h"
#include <Mesh.h>
using namespace DirectX::SimpleMath;

class LineRenderer
{
	//頂点データ
	static std::vector<Vertex3D> sVertices;

	//インデックスデータ
	static std::vector<unsigned int> sIndices;

	// 描画の為の情報（メッシュに関わる情報）
	static IndexBuffer	 sIndexBuffer; // インデックスバッファ
	static VertexBuffer<Vertex3D>	sVertexBuffer; // 頂点バッファ

	// 描画の為の情報（見た目に関わる部分）
	static Shader sShader; // シェーダー
	static bool sIsInitialized;

public:
	static void Init();
	static void DrawLine(Renderer* renderer, const DirectX::SimpleMath::Vector3& start, const DirectX::SimpleMath::Vector3& end, const DirectX::SimpleMath::Vector3& color);
};

