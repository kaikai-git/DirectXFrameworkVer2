#include "MeshRenderer.h"
#include "Transform.h"
#include "GameObject.h"
#include <iostream>
#include "ResourseManager.h"
#include "Renderer.h"
#include "AssetPath.h"

MeshRenderer::MeshRenderer(GameObject* owner, const int& updateOrder, std::string modelFile, std::string texDirectory)
	: Component(owner, updateOrder)
{
	componentName = "MeshRenderer";

	std::string tmpStr1(reinterpret_cast<const char*>(modelMap[modelFile].c_str()), modelMap[modelFile].size());

	//Meshをロード
	std::shared_ptr<StaticMesh>staticMesh = ResourseManager::LoadStaticMesh(tmpStr1, modelTexMap[texDirectory]);

	auto a = staticMesh->GetVertices();
	mVertexBuffer.Create(a);					//頂点バッファを作成
	mIndexBuffer.Create(staticMesh->GetIndices());					//インデックスバッファ作成
	mIndexNum = static_cast<int>(staticMesh->GetIndices().size());
	
	mShader.Create("VertexShader.hlsl","PixelShader.hlsl",InputElementType::MODEL);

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
	// Transform コンポーネントを取得
	Transform* transform = mOwner->GetComponent<Transform>();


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

	mShader.SetGPU();

	ID3D11DeviceContext* devicecontext = Renderer::GetDeviceContext();

	// トポロジーをセット（旧プリミティブタイプ）
	devicecontext->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

	mVertexBuffer.SetGPU();			// 頂点バッファをセット
	mIndexBuffer.SetGPU();			// インデックスバッファをセット

	//マテリアル数分ループ
	for (int i = 0; i < mSubsets.size(); i++)
	{
		//マテリアルをセット(サブセット情報にあるマテリアルインデックスを使用)
		mMaterials[mSubsets[i].materialIdx]->SetGPU();

		if (mMaterials[mSubsets[i].materialIdx]->isTextureEnable())
		{


			auto& texSet = mTextures[mSubsets[i].materialIdx];
			if (texSet->diffuse)mTextures[mSubsets[i].materialIdx]->diffuse->SetGPU();	//diffuseは0番目のレジスタに
		}

		Renderer::GetDeviceContext()->DrawIndexed(
			mSubsets[i].indexNum,								// 描画するインデックス数（面数×３）
			mSubsets[i].indexBase,								// 最初のインデックスバッファの位置
			mSubsets[i].vertexBase
		);						// 頂点バッファの最初から使う
	}

}