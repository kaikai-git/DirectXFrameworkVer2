#pragma once
#include "VertexBuffer.h"
#include "IndexBuffer.h"
#include "Shader.h"
#include <Mesh.h>
using namespace DirectX::SimpleMath;

class LineRenderer
{
	//頂点データ
	std::vector<VERTEX_3D> m_Vertices;

	//インデックスデータ
	std::vector<unsigned int> m_Indices;

	// 描画の為の情報（メッシュに関わる情報）
	IndexBuffer	 m_IndexBuffer; // インデックスバッファ
	VertexBuffer<VERTEX_3D>	m_VertexBuffer; // 頂点バッファ

	// 描画の為の情報（見た目に関わる部分）
	Shader m_Shader; // シェーダー


	//頂点データ
	static std::vector<VERTEX_3D> s_Vertices;

	//インデックスデータ
	static std::vector<unsigned int> s_Indices;

	// 描画の為の情報（メッシュに関わる情報）
	static IndexBuffer	 s_IndexBuffer; // インデックスバッファ
	static VertexBuffer<VERTEX_3D>	s_VertexBuffer; // 頂点バッファ

	// 描画の為の情報（見た目に関わる部分）
	static Shader s_Shader; // シェーダー

public:
	static void Init();
	static void DrawLine(const DirectX::SimpleMath::Vector3& start, const DirectX::SimpleMath::Vector3& end, const DirectX::SimpleMath::Vector3& color);

	LineRenderer(Vector3 start, Vector3 dir, Vector3 color);
	void Draw();
};

