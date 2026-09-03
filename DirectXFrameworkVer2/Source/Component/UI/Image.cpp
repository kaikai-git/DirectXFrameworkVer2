#include "Image.h"

#include "GameObject.h"
#include "RectTransform.h"
#include "ResourseManager.h"
#include "Asset/AssetRegistry.h"
Image::Image(GameObject* owner, const int& updateOrder, const std::string assetKey)
	: Component(owner, updateOrder)
{
	componentName = "Image";

	// キーを保存しておく（デバッグUIで使うため）
	currentImageKey = assetKey;

	// マップから実際のパスを取得してロードする
	std::string filePath = AssetRegistry::GetInstance().GetSpritePath(assetKey);

	if (filePath != "")
	{
		mTexture = ResourseManager::LoadTexture(filePath);

	}

	//// 頂点データ
	mVertices.resize(4);

	mVertices[0].position = DirectX::SimpleMath::Vector3(-0.5f, -0.5f, 0.0f);
	mVertices[1].position = DirectX::SimpleMath::Vector3(-0.5f, 0.5f, 0.0f);
	mVertices[2].position = DirectX::SimpleMath::Vector3(0.5f, -0.5f, 0.0f);
	mVertices[3].position = DirectX::SimpleMath::Vector3(0.5f, 0.5f, 0.0f);

	mVertices[0].color = DirectX::SimpleMath::Color(1, 1, 1, 1);
	mVertices[1].color = DirectX::SimpleMath::Color(1, 1, 1, 1);
	mVertices[2].color = DirectX::SimpleMath::Color(1, 1, 1, 1);
	mVertices[3].color = DirectX::SimpleMath::Color(1, 1, 1, 1);

	mVertices[0].uv = DirectX::SimpleMath::Vector2(0.0f, 1.0f); // 左下
	mVertices[1].uv = DirectX::SimpleMath::Vector2(0.0f, 0.0f); // 左上
	mVertices[2].uv = DirectX::SimpleMath::Vector2(1.0f, 1.0f); // 右下
	mVertices[3].uv = DirectX::SimpleMath::Vector2(1.0f, 0.0f); // 右上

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
	mShader.Create("Shader/UIVertexShader.hlsl", "Shader/UIPixelShader.hlsl", InputElementType::SPRITE);
}

void Image::Start()
{
	rectTransform = mOwner->GetComponent<RectTransform>();
}

void Image::DrawUI(Renderer* renderer)
{
	ID3D11DeviceContext* deviceContext = Renderer::GetDeviceContext();


	if (mTexture)
	{
		mTexture->SetGPU();
	}
	else
	{
		//テクスチャがないなら、前のテクスチャを解除
		ID3D11ShaderResourceView* nullSRV[] = { nullptr };
		deviceContext->PSSetShaderResources(0, 1, nullSRV);	//スロット0のテクスチャ（直前に描画されたテクスチャ）を外す
	}

	{
		const UIRect rect = rectTransform->ResolveRect(
			static_cast<float>(renderer->GetWidth()),
			static_cast<float>(renderer->GetHeight()));

		const float right = rect.left + rect.width;
		const float bottom = rect.top + rect.height;

		mVertices[0].position = DirectX::SimpleMath::Vector3(rect.left, bottom, 0.0f);
		mVertices[1].position = DirectX::SimpleMath::Vector3(rect.left, rect.top, 0.0f);
		mVertices[2].position = DirectX::SimpleMath::Vector3(right, bottom, 0.0f);
		mVertices[3].position = DirectX::SimpleMath::Vector3(right, rect.top, 0.0f);


		mVertexBuffer.Update(mVertices);
	}
	


	deviceContext->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);

	mShader.SetGPU();
	mVertexBuffer.SetGPU();
	mIndexBuffer.SetGPU();

	deviceContext->DrawIndexed(
		static_cast<UINT>(mIndices.size()),
		0,
		0);
}

//画像を差し替え
void Image::SetImage(const std::string& imageKey)
{
	// キーを保存しておく（デバッグUIで使うため）
	currentImageKey = imageKey;

	// マップから実際のパスを取得してロードする
	std::string filePath = AssetRegistry::GetInstance().GetSpritePath(imageKey);

	mTexture = ResourseManager::LoadTexture(filePath);
}

//色を差し替え
void Image::SetColor(const DirectX::SimpleMath::Color& color)
{
	mColor = color;
	for (Vertex2D& vertex : mVertices)
	{
		vertex.color = mColor;
	}
}


void Image::LoadComponent(const nlohmann::json& compJson)
{
	if (compJson.contains("ImagePass"))
	{
		std::string imagePass = compJson["ImagePass"];
		SetImage(imagePass);								//スプライトをセット
	}
}

nlohmann::json Image::SaveComponent()
{
	nlohmann::json compJson;
	compJson["Type"] = componentName;
	compJson["ImagePass"] = currentImageKey;
	return compJson;
}

void Image::DebugComponent()
{
	//プルダウンで差し替え先の画像を選択出来るように

	if (ImGui::BeginCombo("ImageAll", currentImageKey.c_str()))
	{
		for (auto const& [key, path] : AssetRegistry::GetInstance().GetSpriteMap())
		{
			std::string nowSelectSpriteKey = key;

			//現在のレイヤーのみを強調表示用のフラグ
			bool isSelected = (currentImageKey == nowSelectSpriteKey);

			if (ImGui::Selectable(nowSelectSpriteKey.c_str(), isSelected))
			{
				// ユーザーが選んだものをlayerに代入
				SetImage(nowSelectSpriteKey);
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
