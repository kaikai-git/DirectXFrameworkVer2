#include "LineRenderer.h"
#include <iostream>

std::vector<VERTEX_3D> LineRenderer::s_Vertices;
std::vector<unsigned int> LineRenderer::s_Indices;
IndexBuffer LineRenderer::s_IndexBuffer;
VertexBuffer<VERTEX_3D> LineRenderer::s_VertexBuffer;
Shader LineRenderer::s_Shader;

//以下newしない軽量化
void LineRenderer::Init()
{
	s_Vertices.resize(2);
	s_Indices = { 0, 1 };

	s_VertexBuffer.Create(s_Vertices); // 仮データ
	s_IndexBuffer.Create(s_Indices);
	s_Shader.Create("shader/vertexShader.hlsl", "shader/DebugLinePixelShader.hlsl");

}


void LineRenderer::DrawLine(const DirectX::SimpleMath::Vector3& start, const DirectX::SimpleMath::Vector3& end, const DirectX::SimpleMath::Vector3& color)
{

	s_Vertices[0].position = Vector3(start.x, start.y, start.z);	//始点
	s_Vertices[1].position = Vector3(end.x, end.y, end.z);	//終点

	s_Vertices[0].color = Color(color.x, color.y, color.z, 1);
	s_Vertices[1].color = Color(1 - color.x, 1 - color.y, 1 - color.z, 1);


	s_Indices[0] = 0;
	s_Indices[1] = 1;

	s_VertexBuffer.Update(s_Vertices.data(), sizeof(VERTEX_3D) * 2);	//更新

	Matrix r, t, s;

	r = Matrix::CreateFromYawPitchRoll(0, 0, 0);
	t = Matrix::CreateTranslation(0, 0, 0);
	s = Matrix::CreateScale(1, 1, 1);


	Matrix worldmtx;
	worldmtx = s * r * t;
	Renderer::SetWorldMatrix(&worldmtx); // GPUにセット

	// 描画の処理
	ID3D11DeviceContext* devicecontext;
	devicecontext = Renderer::GetDeviceContext();

	// トポロジーをセット（プリミティブタイプ）
	devicecontext->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_LINELIST);

	s_Shader.SetGPU();
	s_VertexBuffer.SetGPU();
	s_IndexBuffer.SetGPU();

	devicecontext->DrawIndexed(
		(UINT)s_Indices.size(),	// 描画するインデックス数
		0,					// 最初のインデックスバッファの位置
		0);
}
