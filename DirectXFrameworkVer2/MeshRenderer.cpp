#include "MeshRenderer.h"

MeshRenderer::MeshRenderer(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
	componentName = "MeshRenderer";


	//// 頂点データ
	//m_Vertices.resize(4);

	//m_Vertices[0].position = Vector3(-0.5f, -0.5f, 0.0f);
	//m_Vertices[1].position = Vector3(-0.5f, 0.5f, 0.0f);
	//m_Vertices[2].position = Vector3(0.5f, -0.5f, 0.0f);
	//m_Vertices[3].position = Vector3(0.5f, 0.5f, 0.0f);

	//m_Vertices[0].color = Color(1, 1, 1, 1);
	//m_Vertices[1].color = Color(1, 1, 1, 1);
	//m_Vertices[2].color = Color(1, 1, 1, 1);
	//m_Vertices[3].color = Color(1, 1, 1, 1);

	//m_Vertices[0].uv = Vector2(0.0f, 1.0f); // 左下
	//m_Vertices[1].uv = Vector2(0.0f, 0.0f); // 左上
	//m_Vertices[2].uv = Vector2(1.0f, 1.0f); // 右下
	//m_Vertices[3].uv = Vector2(1.0f, 0.0f); // 右上

	//// 頂点バッファ生成
	//m_VertexBuffer.Create(m_Vertices);

	//// インデックデータ
	//m_Indices.resize(4);

	//m_Indices[0] = 0;
	//m_Indices[1] = 1;
	//m_Indices[2] = 2;
	//m_Indices[3] = 3;

	//// インデックスバッファ生成
	//m_IndexBuffer.Create(m_Indices);

	//これは外部から渡すようにする
	//// シェーダオブジェクト生成
	//m_Shader.Create("VertexShader.hlsl", "ImagePixelShader.hlsl");	//画像を使うとき
}