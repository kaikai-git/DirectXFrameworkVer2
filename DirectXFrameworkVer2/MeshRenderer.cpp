#include "MeshRenderer.h"
#include "Transform.h"
#include "GameObject.h"
#include <iostream>
#include "ResourseManager.h"
#include "Renderer.h"

MeshRenderer::MeshRenderer(GameObject* owner, const int& updateOrder, std::u8string modelFile, std::string texDirectory)
	: Component(owner, updateOrder)
{
	componentName = "MeshRenderer";

	std::string tmpStr1(reinterpret_cast<const char*>(modelFile.c_str()), modelFile.size());

	//Meshをロード
	std::shared_ptr<StaticMesh>staticMesh = ResourseManager::LoadStaticMesh(tmpStr1, texDirectory);

	vertexBuffer.Create(staticMesh->GetVertices());		//頂点バッファを作成
	indexBuffer.Create(staticMesh->GetIndices());		//インデックスバッファ作成
	indexNum = static_cast<int>(staticMesh->GetIndices().size());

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