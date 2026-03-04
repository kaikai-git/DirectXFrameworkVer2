#include "MeshRenderer.h"
#include "Transform.h"
#include "GameObject.h"
#include <iostream>
#include "ResourseManager.h"
#include "Renderer.h"
MeshRenderer::MeshRenderer(GameObject* owner, const int& updateOrder, const std::string filePath)
	: Component(owner, updateOrder)
{
	componentName = "MeshRenderer";

	std::string tmpStr1(reinterpret_cast<const char*>(filePath.c_str()), filePath.size());

	//Meshをロード


}

MeshRenderer::~MeshRenderer()
{
	srv.Reset(); // 明示的にSRVを解放
}

void MeshRenderer::Start()
{
	transform = mOwner->GetComponent<Transform>();

}

void MeshRenderer::Draw(Renderer* renderer)
{
	ID3D11DeviceContext* deviceContext;

	if (texture)
	{
		texture->SetGPU();
	}
	else
	{
		//テクスチャがないなら、前のテクスチャを解除
		deviceContext = Renderer::GetDeviceContext();
		ID3D11ShaderResourceView* nullSRV[] = { nullptr };
		deviceContext->PSSetShaderResources(0,1, nullSRV);	//スロット0のテクスチャ（直前に描画されたテクスチャ）を外す
	}

	Matrix identity = Matrix::Identity;

	// Transform がなければ単位行列を使用
	if (!transform)
	{
		Matrix identity = Matrix::Identity;
		renderer->SetWorldMatrix(&identity);
	}
	else
	{
		////親子合成済みワールド行列をそのまま GPU にセット
		renderer->SetWorldMatrix(&transform->GetWolrdMatrix());

	}

	//描画の処理
	
	deviceContext = Renderer::GetDeviceContext();

	//トポロジーをセット
	deviceContext->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);

	shader.SetGPU();
	vertexBuffer.SetGPU();
	indexBuffer.SetGPU();

	deviceContext->DrawIndexed(
		(UINT)indices.size(),	//描画するインデックス数
		0,						//最初のインデックスバッファの位置
		0
	);
}