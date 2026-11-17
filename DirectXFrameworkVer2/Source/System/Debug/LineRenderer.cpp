#include "LineRenderer.h"
#include <iostream>

std::vector<Vertex3D> LineRenderer::sVertices;
std::vector<unsigned int> LineRenderer::sIndices;
IndexBuffer LineRenderer::sIndexBuffer;
VertexBuffer<Vertex3D> LineRenderer::sVertexBuffer;
Shader LineRenderer::sShader;
bool LineRenderer::sIsInitialized = false;

//以下newしない軽量化
void LineRenderer::Init()
{
	sIsInitialized = false;
	sVertices.resize(2);
	sIndices = { 0, 1 };

	sVertexBuffer.Create(sVertices); // 仮データ
	sIndexBuffer.Create(sIndices);
	if (FAILED(sShader.Create(
		"Shader/VertexShader.hlsl",
		"Shader/DebugLinePixelShader.hlsl",
		InputElementType::Model)))
	{
		return;
	}

	sIsInitialized = true;

}


void LineRenderer::DrawLine(Renderer* renderer, const DirectX::SimpleMath::Vector3& start, const DirectX::SimpleMath::Vector3& end, const DirectX::SimpleMath::Vector3& color)
{
	if (!renderer)
	{
		return;
	}

	if (!sIsInitialized)
	{
		Init();
		if (!sIsInitialized) return;
	}

	sVertices[0].position = Vector3(start.x, start.y, start.z);	//始点
	sVertices[1].position = Vector3(end.x, end.y, end.z);	//終点

	sVertices[0].color = Color(color.x, color.y, color.z, 1);
	sVertices[1].color = Color(color.x, color.y, color.z, 1);


	sIndices[0] = 0;
	sIndices[1] = 1;

	sVertexBuffer.Update(sVertices);	//更新

	Matrix r, t, s;

	r = Matrix::CreateFromYawPitchRoll(0, 0, 0);
	t = Matrix::CreateTranslation(0, 0, 0);
	s = Matrix::CreateScale(1, 1, 1);


	Matrix worldmtx;
	worldmtx = s * r * t;
	renderer->SetWorldMatrix(&worldmtx); // GPUにセット

	// 描画の処理
	ID3D11DeviceContext* devicecontext;
	devicecontext = Renderer::GetDeviceContext();

	// トポロジーをセット（プリミティブタイプ）
	devicecontext->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_LINELIST);

	sShader.SetGPU();
	sVertexBuffer.SetGPU();
	sIndexBuffer.SetGPU();

	devicecontext->DrawIndexed(
		(UINT)sIndices.size(),	// 描画するインデックス数
		0,					// 最初のインデックスバッファの位置
		0);
}
