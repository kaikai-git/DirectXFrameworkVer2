#include "MeshRenderer.h"
#include "SceneManager.h"
#include "GameObject.h"
#include "Transform.h"
#include "GameObject.h"
#include <iostream>
#include "ResourseManager.h"
#include "Renderer.h"
#include "System/Render/Shadow/ShadowRenderer.h"
#include "Asset/AssetRegistry.h"
#include "AssetSelectorGUI.h"
#include "OutlineGeometry.h"
#include <cmath>

/**
 * @brief 設定値と確認専用値を登録し、InspectorとJSONで定義を共有する
 * @param owner 所有するゲームオブジェクト
 * @param updateOrder 更新順序
 * @param modelFile 初期モデルキー
 * @param texDirectory 初期テクスチャキー
 */
MeshRenderer::MeshRenderer(GameObject* owner, const int& updateOrder, std::string modelFile, std::string texDirectory)
	: Component(owner, updateOrder)
{
	// 設定値の表示と永続化を同じ定義にまとめ、親クラスのPropertyにも追加する。
	RegisterBoolProperty("DrawMesh", "Draw Input Geometry", mDrawMesh);
	RegisterBoolProperty("CastShadow", "Cast Shadow", mCastShadow);
	RegisterBoolProperty("OutlineEnabled", "Outline Enabled", mOutlineEnabled);
	RegisterFloatProperty("OutlineWidth", "Outline Width (local units)", mOutlineWidth, 0.001f, 0.0f, 1.0f);
	RegisterColor4Property("OutlineColor", "Outline Color", mOutlineColor, PropertyFlags::Default, true);


	SetModel(modelFile, texDirectory);
	
}


MeshRenderer::~MeshRenderer()
{
}

void MeshRenderer::Draw(Renderer* renderer)
{
	if (!mDrawMesh || !mShader.IsValid())
	{
		return;
	}
	if (!mTransform) return;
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
		mSubsets.empty() ||
		!mTransform)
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

/**
 * @brief 旧シーンの輪郭設定の既定値を維持し、アセット差し替えを既存経路で行う
 * @param compJson 読込元のComponent設定
 */
void MeshRenderer::LoadComponent(const nlohmann::json& compJson)
{
	// 旧シーンで省略されていた輪郭・影の初期値を維持する。
	mOutlineEnabled = false;
	mOutlineWidth = 0.03f;
	mOutlineColor = Color(1.0f, 0.8f, 0.0f, 1.0f);
	mCastShadow = true;
	Component::LoadComponent(compJson);
	SetOutlineWidth(mOutlineWidth);
	if (compJson.contains("ModelPass"))
	{
		currentModelKey = compJson["ModelPass"];
		currentTexKey = compJson.value("TexPass", currentTexKey);
		SetModel(currentModelKey, currentTexKey);
	}
}

nlohmann::json MeshRenderer::SaveComponent()
{
	auto compJson = Component::SaveComponent();
	compJson["ModelPass"] = currentModelKey;
	compJson["TexPass"] = currentTexKey;
	return compJson;
}

void MeshRenderer::DebugComponent()
{
	const float previousOutlineWidth = mOutlineWidth;
	Component::DebugComponent();
	// 無限値などの防御処理も通常のSetterと同じ経路へそろえる。
	if (previousOutlineWidth != mOutlineWidth) SetOutlineWidth(mOutlineWidth);
	ImGui::BeginDisabled(mOwner->IsPrefabInstance() && SceneManager::GetInstance().IsEditMode());
	// モデル選択
	std::string selectedModelKey = currentModelKey;
	if (AssetSelectorGUI::Draw(
		"ModelAll",
		selectedModelKey,
		AssetRegistry::GetInstance().GetModelMap()))
	{
		SetModel(selectedModelKey, selectedModelKey);
	}
	ImGui::EndDisabled();
}
