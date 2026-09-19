#include "MeshRenderer.h"
#include "Transform.h"
#include "GameObject.h"
#include <iostream>
#include "ResourseManager.h"
#include "Renderer.h"
#include "ShadowRenderer.h"
#include "Asset/AssetRegistry.h"
#include "AssetSelectorGUI.h"
#include "OutlineGeometry.h"
#include <cmath>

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
	mTransform = mOwner ? mOwner->GetComponent<Transform>() : nullptr;
}

void MeshRenderer::Draw(Renderer* renderer)
{
	if (!mDrawMesh || !mShader.IsValid())
	{
		return;
	}
	Matrix world = mTransform->GetWolrdMatrix();
	renderer->SetWorldMatrix(&world);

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
    // 全サブセットの深度が揃ってから、同じモデルの背面を描画する。
    if (mOutlineEnabled && mOutlineWidth > 0.0f)
    {
        mOutlineVertexBuffer.SetGPU();
        renderer->DrawMeshOutline(mSubsets, mOutlineWidth, mOutlineColor);
        mVertexBuffer.SetGPU();
    }
}

/**
 * @brief 通常描画と同じTransform由来の行列を使用して静的メッシュの影を描画する
 * @param shadowRenderer Shadow PassとShadow用ConstantBufferを管理するRenderer
 */
void MeshRenderer::DrawShadow(ShadowRenderer& shadowRenderer)
{
	if (!mDrawMesh ||
		!mCastShadow ||
		!mStaticMesh ||
		mIndexNum <= 0 ||
		mSubsets.empty())
	{
		return;
	}

	// ShadowRendererがPOSITIONを読む場合も、頂点全体のstrideはVertex3Dのまま維持する。
	mVertexBuffer.SetGPU();
	mIndexBuffer.SetGPU();

	// 通常描画と同じTransformを使い、シルエットと影の位置ずれを防ぐ。
	const Matrix world = mTransform->GetWolrdMatrix();
	shadowRenderer.DrawMesh(world, mSubsets);
}


void MeshRenderer::SetOutlineWidth(float width)
{
    mOutlineWidth = std::isfinite(width) && width > 0.0f ? width : 0.0f;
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

	const auto& a = mStaticMesh->GetVertices();
	mVertexBuffer.Create(a);					//頂点バッファを作成
	// ロード時だけ計算し、共有StaticMeshや照明用法線は変更しない。
	mOutlineVertexBuffer.Create(OutlineGeometry::BuildVertices(a));
	mIndexBuffer.Create(mStaticMesh->GetIndices());					//インデックスバッファ作成
	mIndexNum = static_cast<int>(mStaticMesh->GetIndices().size());

	if (FAILED(mShader.Create("Shader/ModelVertexShader.hlsl", "Shader/ModelPixelShader.hlsl", InputElementType::MODEL)))
	{
		return;
	}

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
    // 旧シーンに設定がない場合は、従来どおりアウトライン描画を無効にする。
    mOutlineEnabled = compJson.value("OutlineEnabled", false);
    SetOutlineWidth(compJson.value("OutlineWidth", 0.03f));
    mOutlineColor = Color(1.0f, 0.8f, 0.0f, 1.0f);
	mCastShadow = compJson.value("CastShadow", true);
    if (compJson.contains("OutlineColor"))
    {
        const auto& color = compJson["OutlineColor"];
        mOutlineColor = Color(color.value("r", 1.0f), color.value("g", 0.8f),
            color.value("b", 0.0f), color.value("a", 1.0f));
    }
	if (compJson.contains("ModelPass"))
	{
		currentModelKey = compJson["ModelPass"];
		currentTexKey = compJson["TexPass"];
		mDrawMesh = compJson.value("DrawMesh", true);

		SetModel(currentModelKey,currentTexKey);								//スプライトをセット
	}
}

nlohmann::json MeshRenderer::SaveComponent()
{
	nlohmann::json compJson;
	compJson["Type"] = componentName;	//読み込み時にどのコンポーネントか判別するため
	compJson["DrawMesh"] = mDrawMesh;
	compJson["CastShadow"] = mCastShadow;
    compJson["OutlineEnabled"] = mOutlineEnabled;
    compJson["OutlineWidth"] = mOutlineWidth;
    compJson["OutlineColor"] = {
        { "r", mOutlineColor.x }, { "g", mOutlineColor.y },
        { "b", mOutlineColor.z }, { "a", mOutlineColor.w }
    };

	compJson["ModelPass"] = currentModelKey;
	compJson["TexPass"] = currentTexKey;

	return compJson;
}

void MeshRenderer::DebugComponent()
{
	ImGui::Checkbox(
		"Draw Input Geometry",
		&mDrawMesh);
	ImGui::Checkbox("Cast Shadow", &mCastShadow);
    ImGui::Checkbox("Outline Enabled", &mOutlineEnabled);
    if (ImGui::DragFloat("Outline Width (local units)", &mOutlineWidth, 0.001f, 0.0f, 1.0f))
    {
        SetOutlineWidth(mOutlineWidth);
    }
    ImGui::ColorEdit4("Outline Color", &mOutlineColor.x);

	// モデル選択
	std::string selectedModelKey = currentModelKey;
	if (AssetSelectorGUI::Draw(
		"ModelAll",
		selectedModelKey,
		AssetRegistry::GetInstance().GetModelMap()))
	{
		SetModel(selectedModelKey, selectedModelKey);
	}
}
