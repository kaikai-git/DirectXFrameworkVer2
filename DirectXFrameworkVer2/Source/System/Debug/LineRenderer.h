#pragma once
#include "VertexBuffer.h"
#include "IndexBuffer.h"
#include "Shader.h"
#include <Mesh.h>
using namespace DirectX::SimpleMath;

class LineRenderer
{
	//頂点データ
	static std::vector<VERTEX_3D> s_Vertices;

	//インデックスデータ
	static std::vector<unsigned int> s_Indices;

	// 描画の為の情報（メッシュに関わる情報）
	static IndexBuffer	 s_IndexBuffer; // インデックスバッファ
	static VertexBuffer<VERTEX_3D>	s_VertexBuffer; // 頂点バッファ

	// 描画の為の情報（見た目に関わる部分）
	static Shader s_Shader; // シェーダー
	static bool s_IsInitialized;

public:
	static void Init();
	static void DrawLine(Renderer* renderer, const DirectX::SimpleMath::Vector3& start, const DirectX::SimpleMath::Vector3& end, const DirectX::SimpleMath::Vector3& color);
};

