#include "SpriteRenderer.h"
#include "Transform.h"
#include "GameObject.h"
#include <iostream>
#include "ResourseManager.h"
#include "Renderer.h"
#include "Asset/AssetRegistry.h"
SpriteRenderer::SpriteRenderer(GameObject* owner, const int& updateOrder, const std::string assetKey)
	: Component(owner, updateOrder)
{
	componentName = "SpriteRenderer";


	// キーを保存しておく（デバッグUIで使うため）
	currentSpriteKey = assetKey;

	// マップから実際のパスを取得してロードする
	std::string filePath = AssetRegistry::GetInstance().GetSpritePath(assetKey);

	if (filePath != "")
	{
		mTexture = ResourseManager::LoadTexture(filePath);

	}

	//// 頂点データ
	mVertices.resize(4);

	mVertices[0].position = Vector3(-0.5f, -0.5f, 0.0f);
	mVertices[1].position = Vector3(-0.5f, 0.5f, 0.0f);
	mVertices[2].position = Vector3(0.5f, -0.5f, 0.0f);
	mVertices[3].position = Vector3(0.5f, 0.5f, 0.0f);

	mVertices[0].color = Color(1, 1, 1, 1);
	mVertices[1].color = Color(1, 1, 1, 1);
	mVertices[2].color = Color(1, 1, 1, 1);
	mVertices[3].color = Color(1, 1, 1, 1);

	mVertices[0].uv = Vector2(0.0f, 1.0f); // 左下
	mVertices[1].uv = Vector2(0.0f, 0.0f); // 左上
	mVertices[2].uv = Vector2(1.0f, 1.0f); // 右下
	mVertices[3].uv = Vector2(1.0f, 0.0f); // 右上

	//// 頂点バッファ生成
	mVertexBuffer.Create(mVertices);

	//// インデックデータ
	mIndices.resize(4);

	mIndices[0] = 0;
	mIndices[1] = 1;
	mIndices[2] = 2;
	mIndices[3] = 3;

	//// インデックスバッファ生成
	mIndexBuffer.Create(mIndices);

	//これは外部から渡すようにする
	//// シェーダオブジェクト生成
	mShader.Create("Shader/VertexShader.hlsl", "Shader/PixelShader.hlsl", InputElementType::SPRITE);
}

SpriteRenderer::~SpriteRenderer()
{
	mSrv.Reset(); // 明示的にSRVを解放
}

void SpriteRenderer::Start()
{
}

void SpriteRenderer::Draw(Renderer* renderer)
{
	ID3D11DeviceContext* deviceContext;

	if (mTexture)
	{
		mTexture->SetGPU();
	}
	else
	{
		//テクスチャがないなら、前のテクスチャを解除
		deviceContext = Renderer::GetDeviceContext();
		ID3D11ShaderResourceView* nullSRV[] = { nullptr };
		deviceContext->PSSetShaderResources(0, 1, nullSRV);	//スロット0のテクスチャ（直前に描画されたテクスチャ）を外す
	}

	Matrix identity = Matrix::Identity;

	// Transform がなければ単位行列を使用

	transform = mOwner->GetComponent<Transform>();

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

	mShader.SetGPU();
	mVertexBuffer.SetGPU();
	mIndexBuffer.SetGPU();

	deviceContext->DrawIndexed(
		(UINT)mIndices.size(),	//描画するインデックス数
		0,						//最初のインデックスバッファの位置
		0
	);
}

//画像を差し替え
void SpriteRenderer::SetSprite(const std::string& spriteKey)
{
	// キーを保存しておく（デバッグUIで使うため）
	currentSpriteKey = spriteKey;

	// マップから実際のパスを取得してロードする
	std::string filePath = AssetRegistry::GetInstance().GetSpritePath(spriteKey);

	mTexture = ResourseManager::LoadTexture(filePath);
}

/// <summary>
/// コンポーネントのロード
/// </summary>
/// <param name="compJson">コンポーネントの情報</param>
void SpriteRenderer::LoadComponent(const nlohmann::json& compJson)
{
	if (compJson.contains("SpritePass"))
	{
		std::string spritePass = compJson["SpritePass"];
		SetSprite(spritePass);								//スプライトをセット
	}
}


nlohmann::json SpriteRenderer::SaveComponent()
{
	nlohmann::json compJson;
	compJson["Type"] = componentName;	//読み込み時にどのコンポーネントか判別するため

	compJson["SpritePass"] = currentSpriteKey;

	return compJson;
}

void SpriteRenderer::DebugComponent()
{
	//プルダウンで差し替え先の画像を選択出来るように

	if (ImGui::BeginCombo("SpriteAll", currentSpriteKey.c_str()))
	{
		for (auto const& [key,path] :AssetRegistry::GetInstance().GetSpriteMap())
		{
			std::string nowSelectSpriteKey = key;

			//現在のレイヤーのみを強調表示用のフラグ
			bool isSelected = (currentSpriteKey == nowSelectSpriteKey);

			if (ImGui::Selectable(nowSelectSpriteKey.c_str(), isSelected))
			{
				// ユーザーが選んだものをlayerに代入
				SetSprite(nowSelectSpriteKey);
			}

			// 選択中の項目にフォーカスを当てる
			if (isSelected)
			{
				ImGui::SetItemDefaultFocus();
			}
		}
		ImGui::EndCombo();
	}

}
