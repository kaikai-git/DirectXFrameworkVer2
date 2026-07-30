#include "MeshRenderer.h"
#include "Transform.h"
#include "GameObject.h"
#include <iostream>
#include "ResourseManager.h"
#include "Renderer.h"
#include "Asset/AssetRegistry.h"

MeshRenderer::MeshRenderer(GameObject* owner, const int& updateOrder, std::string modelFile, std::string texDirectory)
	: Component(owner, updateOrder)
{
	componentName = "MeshRenderer";

	SetModel(modelFile, texDirectory);
	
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
			if (texSet &&texSet->diffuse)mTextures[mSubsets[i].materialIdx]->diffuse->SetGPU();	//diffuseは0番目のレジスタに
			else
			{
				// 有効フラグは立っているがテクスチャの実体がない場合、前の描画を消す
				ID3D11ShaderResourceView* nullSRV[] = { nullptr };
				Renderer::GetDeviceContext()->PSSetShaderResources(0, 1, nullSRV);
			}
		}
		else
		{
			// テクスチャを使用しないマテリアルの場合、前のテクスチャが残らないよう解除
			ID3D11ShaderResourceView* nullSRV[] = { nullptr };
			Renderer::GetDeviceContext()->PSSetShaderResources(0, 1, nullSRV);
		}

		Renderer::GetDeviceContext()->DrawIndexed(
			mSubsets[i].indexNum,								// 描画するインデックス数（面数×３）
			mSubsets[i].indexBase,								// 最初のインデックスバッファの位置
			mSubsets[i].vertexBase
		);						// 頂点バッファの最初から使う
	}

}

/**
 * @brief 描画するモデルをセットする
 *
 * @param modelKey　モデルのキー名前
 * @param texKey	テクスチャのキー名
 */
void MeshRenderer::SetModel(std::string modelKey, std::string texKey)
{
	////現在のキーを保存
	currentModelKey = modelKey;
	currentTexKey = texKey;

	const std::string modelPath =AssetRegistry::GetInstance().GetModelPath(currentModelKey);

	if (modelPath.empty())
	{
		std::cerr
			<< "Model not found: "
			<< modelKey
			<< std::endl;

		return;
	}

	// モデルファイルが存在するフォルダを取得
	const std::string textureDirectory =std::filesystem::path(modelPath).parent_path().generic_string();

	//Meshをロード
	mStaticMesh = ResourseManager::LoadStaticMesh(modelPath, textureDirectory);

	if (!mStaticMesh)
	{
		std::cerr << "StaticMesh load failed: "
			<< modelPath << std::endl;
		return;
	}

	//ロードが成功したら以前のモデルデータを消去
	mMaterials.clear();
	mSubsets.clear();
	mTextures.clear();

	auto a = mStaticMesh->GetVertices();
	mVertexBuffer.Create(a);					//頂点バッファを作成
	mIndexBuffer.Create(mStaticMesh->GetIndices());					//インデックスバッファ作成
	mIndexNum = static_cast<int>(mStaticMesh->GetIndices().size());

	mShader.Create("Shader/VertexShader.hlsl", "Shader/PixelShader.hlsl", InputElementType::MODEL);

	//サブセット情報取得
	mSubsets = mStaticMesh->GetSubsets();

	//テクスチャ情報取得
	mTextures = mStaticMesh->GetTextures();

	//マテリアル情報取得
	std::vector<MATERIAL> materials = mStaticMesh->GetMaterials();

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



void MeshRenderer::LoadComponent(const nlohmann::json& compJson)
{
	if (compJson.contains("ModelPass"))
	{
		currentModelKey = compJson["ModelPass"];
		currentTexKey = compJson["TexPass"];

		SetModel(currentModelKey,currentTexKey);								//スプライトをセット
	}
}

nlohmann::json MeshRenderer::SaveComponent()
{
	nlohmann::json compJson;
	compJson["Type"] = componentName;	//読み込み時にどのコンポーネントか判別するため

	compJson["ModelPass"] = currentModelKey;
	compJson["TexPass"] = currentTexKey;

	return compJson;
}

//void MeshRenderer::SetTexture()
//{
//
//}

void MeshRenderer::DebugComponent()
{
	// モデル選択
	if (ImGui::BeginCombo("ModelAll", currentModelKey.c_str()))
	{
		for (auto const& [key, path] : AssetRegistry::GetInstance().GetModelMap())
		{
			bool isSelected = (currentModelKey == key);
			if (ImGui::Selectable(key.c_str(), isSelected))
			{
				SetModel(key, key); //メッシュに紐づいているテクスチャでロード
			}
			if (isSelected) ImGui::SetItemDefaultFocus();
		}
		ImGui::EndCombo();
	}

	// テクスチャ選択
	//if (ImGui::BeginCombo("Texture All", currentTexKey.c_str()))
	//{
	//	for (auto const& [key, path] : modelTexMap)
	//	{
	//		bool isSelected = (currentTexKey == key);
	//		if (ImGui::Selectable(key.c_str(), isSelected))
	//		{
	//			//SetTexture(key); // テクスチャだけ変える
	//		}
	//		if (isSelected) ImGui::SetItemDefaultFocus();
	//	}
	//	ImGui::EndCombo();
	//}
}
