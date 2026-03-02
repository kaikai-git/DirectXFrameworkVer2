//#include "MeshRenderer.h"
//#include "Transform.h"
//#include "GameObject.h"
//#include <iostream>
//#include "ResourseManager.h"
//#include "Renderer.h"
//MeshRenderer::MeshRenderer(GameObject* owner, const int& updateOrder, const std::string filePath)
//	: Component(owner, updateOrder)
//{
//	componentName = "MeshRenderer";
//
//	if (filePath != "")
//	{
//		texture = ResourseManager::LoadTexture(filePath);
//
//	}
//
//	//// 頂点データ
//	vertices.resize(4);
//
//	vertices[0].position = Vector3(-0.5f, -0.5f, 0.0f);
//	vertices[1].position = Vector3(-0.5f, 0.5f, 0.0f);
//	vertices[2].position = Vector3(0.5f, -0.5f, 0.0f);
//	vertices[3].position = Vector3(0.5f, 0.5f, 0.0f);
//
//	vertices[0].color = Color(1, 0, 0, 1);
//	vertices[1].color = Color(1, 0, 0, 1);
//	vertices[2].color = Color(1, 1, 1, 1);
//	vertices[3].color = Color(1, 1, 1, 1);
//
//	vertices[0].uv = Vector2(0.0f, 1.0f); // 左下
//	vertices[1].uv = Vector2(0.0f, 0.0f); // 左上
//	vertices[2].uv = Vector2(1.0f, 1.0f); // 右下
//	vertices[3].uv = Vector2(1.0f, 0.0f); // 右上
//
//	//// 頂点バッファ生成
//	vertexBuffer.Create(vertices);
//
//	//// インデックデータ
//	indices.resize(4);
//
//	indices[0] = 0;
//	indices[1] = 1;
//	indices[2] = 2;
//	indices[3] = 3;
//
//	//// インデックスバッファ生成
//	indexBuffer.Create(indices);
//
//	//これは外部から渡すようにする
//	//// シェーダオブジェクト生成
//	shader.Create("VertexShader.hlsl", "PixelShader.hlsl");	
//}
//
//MeshRenderer::~MeshRenderer()
//{
//	srv.Reset(); // 明示的にSRVを解放
//}
//
//void MeshRenderer::Start()
//{
//	transform = mOwner->GetComponent<Transform>();
//
//}
//
//void MeshRenderer::Draw(Renderer* renderer)
//{
//	ID3D11DeviceContext* deviceContext;
//
//	if (texture)
//	{
//		texture->SetGPU();
//	}
//	else
//	{
//		//テクスチャがないなら、前のテクスチャを解除
//		deviceContext = Renderer::GetDeviceContext();
//		ID3D11ShaderResourceView* nullSRV[] = { nullptr };
//		deviceContext->PSSetShaderResources(0,1, nullSRV);	//スロット0のテクスチャ（直前に描画されたテクスチャ）を外す
//	}
//
//	Matrix identity = Matrix::Identity;
//
//	// Transform がなければ単位行列を使用
//	if (!transform)
//	{
//		Matrix identity = Matrix::Identity;
//		renderer->SetWorldMatrix(&identity);
//	}
//	else
//	{
//		////親子合成済みワールド行列をそのまま GPU にセット
//		renderer->SetWorldMatrix(&transform->GetWolrdMatrix());
//
//	}
//
//	//描画の処理
//	
//	deviceContext = Renderer::GetDeviceContext();
//
//	//トポロジーをセット
//	deviceContext->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
//
//	shader.SetGPU();
//	vertexBuffer.SetGPU();
//	indexBuffer.SetGPU();
//
//	deviceContext->DrawIndexed(
//		(UINT)indices.size(),	//描画するインデックス数
//		0,						//最初のインデックスバッファの位置
//		0
//	);
//}