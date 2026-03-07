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

	mVertexBuffer.Create(staticMesh->GetVertices());					//頂点バッファを作成
	mIndexBuffer.Create(staticMesh->GetIndices());					//インデックスバッファ作成
	mIndexNum = static_cast<int>(staticMesh->GetIndices().size());
	
	mShader.Create("VertexShader.hlsl","PixelShader.hlsl");

	//サブセット情報取得
	mSubsets = staticMesh->GetSubsets();

	//テクスチャ情報取得
	mTextures = staticMesh->GetTextures();

	//マテリアル情報取得
	std::vector<MATERIAL> materials = staticMesh->GetMaterials();

	//マテリアル数分ループ
	for (int i = 0; i < materials.size(); i++)
	{
		//マテリアルオブジェクト生成
		std::unique_ptr<Material>m = std::make_unique<Material>();

		//マテリアル情報をセット
		m->Create(materials[i]);

		//マテリアルオブジェクトを配列に追加
		mMaterials.push_back(std::move(m));
	}

}

MeshRenderer::~MeshRenderer()
{
}

void MeshRenderer::Start()
{

}

void MeshRenderer::Draw(Renderer* renderer)
{

}