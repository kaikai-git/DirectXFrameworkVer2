#include "MeshRenderer.h"
#include "Transform.h"
#include "GameObject.h"
#include <iostream>
#include "ResourceManager.h"
#include "Renderer.h"
#include "System/Render/Shadow/ShadowRenderer.h"
#include "Asset/AssetRegistry.h"
#include "AssetSelectorGUI.h"
#include "Physics/MathUtility.h"
#include "MeshRaycast.h"
#include "StaticMesh.h"
#include <cmath>

/**
 * @details
 * - Inspector と JSON で共有する描画設定を登録する
 * - 初期モデルのキーを指定された場合だけメッシュを読み込む
 */
MeshRenderer::MeshRenderer(GameObject* owner, int updateOrder, std::string modelFile, std::string texDirectory)
	: Component(owner, updateOrder)
{
	// 設定値の表示と永続化を同じ定義にまとめ、親クラスのPropertyにも追加する。
	RegisterBoolProperty("DrawMesh", "メッシュ描画", mDrawMesh);
	RegisterBoolProperty("IncludeInNavMeshBake", "NavMeshベイク対象", mIsIncludedInNavMeshBake);
	RegisterBoolProperty("CastShadow", "影を落とす", mCastShadow);
	RegisterBoolProperty("OutlineEnabled", "輪郭線表示", mOutlineEnabled);
	RegisterFloatProperty("OutlineWidth", "輪郭線の太さ (ローカル単位)", mOutlineWidth, 0.001f, 0.0f, 1.0f);
	RegisterColor4Property("OutlineColor", "輪郭線の色", mOutlineColor, PropertyFlags::Default, true);


	// シーンから生成する場合は、LoadComponentでモデルが決まるまで読み込みを待つ。
	if (!modelFile.empty())
	{
		SetModel(modelFile, texDirectory);
	}
	
}


MeshRenderer::~MeshRenderer()
{
}

bool MeshRenderer::BindDrawShader()
{
	// 手に持っている間は周囲が暗くても見分けられるよう、ライトと影を計算しないシェーダーに差し替える。
	// Unlit用の作成に失敗していた場合は、アイテムが映らなくなるより通常のライティングで描くほうを選ぶ。
	if (mIsUnlit && mUnlitShader.IsValid())
	{
		mUnlitShader.SetGPU();
		return true;
	}
	mShader.SetGPU();
	return true;
}

/**
 * @brief ライトと影を無視して素材の色のまま描画するかを切り替える
 *
 * Unlit用のシェーダーは、初めてtrueを指定したときに作成する。
 * 作成に失敗した場合は、通常のライティングで描画を続ける。
 * @param unlit ライティングを無視する場合はtrue
 */
void MeshRenderer::SetUnlit(bool unlit)
{
	mIsUnlit = unlit;

	// Unlitを使うのは手に持ったアイテムだけなので、全MeshRendererで用意せずに初めて必要になったときに作る。
	// 通常はビルド時に出力した.csoを読むだけで済むため、プレイ中に拾った瞬間に作っても描画は止まらない。
	if (!unlit || mUnlitShader.IsValid())
	{
		return;
	}
	if (FAILED(mUnlitShader.Create("Shader/ModelVertexShader.hlsl", "Shader/UnlitModelPixelShader.hlsl", InputElementType::Model)))
	{
		std::cerr << "MeshRenderer: Unlit shader creation failed." << std::endl;
	}
}

void MeshRenderer::Draw(Renderer* renderer)
{
	if (!mDrawMesh || !mShader.IsValid() || !mStaticMesh)
	{
		return;
	}
	if (!mTransform) return;
	Matrix world = mTransform->GetMutableWorldMatrix();
	renderer->SetWorldMatrix(&world);

	if (!BindDrawShader())
	{
		return;
	}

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

		if (mMaterials[mSubsets[i].materialIdx]->IsTextureEnabled())
		{


			std::shared_ptr<Texture::TextureType>& texSet = mTextures[mSubsets[i].materialIdx];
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
 * @details
 * - メッシュを描画しない設定か、描画できる状態に無ければ当たらないものとして終了する
 * - モデルの頂点とローカル空間の範囲、描画と同じサブセットとワールド行列で、レイが最初に当たる面を求める
 */
bool MeshRenderer::RaycastMesh(const Physics::Ray& ray, float& outDistance) const
{
	outDistance = 0.0f;
	// 描画しないメッシュは画面に見えないため、クリックで当たらないようにする。
	if (!mDrawMesh || !mShader.IsValid() || !mStaticMesh || !mTransform)
	{
		return false;
	}

	MeshRaycast::MeshRaycastInput input;
	input.vertices = &mStaticMesh->GetVertices();
	input.indices = &mStaticMesh->GetIndices();
	input.subsets = &mSubsets;
	input.localBounds = &mStaticMesh->GetBounds();
	input.world = mTransform->GetWorldMatrix();
	return MeshRaycast::Raycast(ray, input, outDistance);
}

/**
 * @brief 各ライトの視錐台で静的メッシュをカリングし、通常描画と同じ姿勢で影を描画する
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

	// 通常描画と同じTransformを使い、シルエットと影の位置ずれを防ぐ。
	const Matrix world = mTransform->GetMutableWorldMatrix();
	const MeshBounds& bounds = mStaticMesh->GetBounds();
	if (bounds.IsValid())
	{
		DirectX::BoundingBox localBounds;
		DirectX::BoundingBox::CreateFromPoints(localBounds, bounds.min, bounds.max);
		DirectX::XMFLOAT3 corners[DirectX::BoundingBox::CORNER_COUNT];
		localBounds.GetCorners(corners);
		bool finite = true;
		// 回転・負スケール・親の非一様スケールを含めて全八頂点を変換し、保守的なワールドAABBを作る。
		for (DirectX::XMFLOAT3& corner : corners)
		{
			DirectX::XMStoreFloat3(&corner, DirectX::XMVector3TransformCoord(DirectX::XMLoadFloat3(&corner), world));
			finite = finite && MathUtility::IsFinite(corner);
		}
		// 不定値の境界を衝突判定へ渡さず、境界を取得できない場合と同じく描画を優先する。
		if (finite)
		{
			DirectX::BoundingBox worldBounds;
			DirectX::BoundingBox::CreateFromPoints(worldBounds, DirectX::BoundingBox::CORNER_COUNT, corners, sizeof(corners[0]));
			// 視錐台境界の丸め誤差で影が点滅しないよう、判定境界だけをごく小さく広げる。
			worldBounds.Extents.x += 0.0001f;
			worldBounds.Extents.y += 0.0001f;
			worldBounds.Extents.z += 0.0001f;
			if (!shadowRenderer.IsVisibleInPass(worldBounds))
			{
				shadowRenderer.RecordCulledDraws(static_cast<std::uint32_t>(mSubsets.size()));
				return;
			}
		}
	}

	// ShadowRendererがPOSITIONを読む場合も、頂点全体のstrideはVertex3Dのまま維持する。
	mVertexBuffer.SetGPU();
	mIndexBuffer.SetGPU();

	shadowRenderer.DrawMesh(world, mSubsets);
}


void MeshRenderer::SetOutlineWidth(float width)
{
    mOutlineWidth = std::isfinite(width) && width > 0.0f ? width : 0.0f;
}

/**
 * @details
 * - 選択したキーを記録し、未選択なら描画とレイ判定に使うメッシュを外して終了する
 * - モデルのパスを解決し、メッシュを読み込めなければ終了する
 * - 頂点とインデックスのバッファを作成し、シェーダーの準備に失敗した場合は終了する
 * - サブセットに対応するテクスチャとマテリアルを設定する
 */
void MeshRenderer::SetModel(std::string modelKey, std::string texKey)
{
	mCurrentModelKey = modelKey;
	mCurrentTexKey = texKey;

	if (modelKey.empty())
	{
		mStaticMesh.reset();
		mSubsets.clear();
		mMaterials.clear();
		mTextures.clear();
		mIndexNum = 0;
		return;
	}

	const std::string modelPath =AssetRegistry::GetInstance().GetModelPath(mCurrentModelKey);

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
	mStaticMesh = ResourceManager::LoadStaticMesh(modelPath, textureDirectory);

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

	const std::vector<Vertex3D>& a = mStaticMesh->GetVertices();
	mVertexBuffer.Create(a);					//頂点バッファを作成
	// 輪郭用の頂点はStaticMeshの読み込み時に求めたものを共有し、照明用法線は変更しない。
	mOutlineVertexBuffer.Create(mStaticMesh->GetOutlineVertices());
	mIndexBuffer.Create(mStaticMesh->GetIndices());					//インデックスバッファ作成
	mIndexNum = static_cast<int>(mStaticMesh->GetIndices().size());

	// シェーダーはモデルに依存しないため、作成済みならモデルを差し替えても作り直さない。
	// ModelPixelShaderの実行時コンパイルはDebugビルドで数百ミリ秒かかり、
	// ライターの蓋の開閉のようにプレイ中にモデルを切り替えると、そのたびに画面が止まってしまう。
	if (!mShader.IsValid() &&
		FAILED(mShader.Create("Shader/ModelVertexShader.hlsl", "Shader/ModelPixelShader.hlsl", InputElementType::Model)))
	{
		return;
	}

	//サブセット情報取得
	mSubsets = mStaticMesh->GetSubsets();

	//テクスチャ情報取得
	mTextures = mStaticMesh->GetTextures();

	//マテリアル情報取得
	std::vector<MaterialData> materials = mStaticMesh->GetMaterials();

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
		mCurrentModelKey = compJson["ModelPass"];
		mCurrentTexKey = compJson.value("TexPass", mCurrentTexKey);
		SetModel(mCurrentModelKey, mCurrentTexKey);
	}
}

nlohmann::json MeshRenderer::SaveComponent()
{
	nlohmann::json compJson = Component::SaveComponent();
	compJson["ModelPass"] = mCurrentModelKey;
	compJson["TexPass"] = mCurrentTexKey;
	return compJson;
}

void MeshRenderer::DebugComponent()
{
	const float previousOutlineWidth = mOutlineWidth;
	Component::DebugComponent();
	// 無限値などの防御処理も通常のSetterと同じ経路へそろえる。
	if (previousOutlineWidth != mOutlineWidth) SetOutlineWidth(mOutlineWidth);
	// モデル選択
	std::string selectedModelKey = mCurrentModelKey;
	if (AssetSelectorGUI::Draw(
		"モデル",
		selectedModelKey,
		AssetRegistry::GetInstance().GetModelMap()))
	{
		SetModel(selectedModelKey, selectedModelKey);
	}
}
