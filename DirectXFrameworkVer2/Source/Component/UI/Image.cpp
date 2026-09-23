#include "Image.h"

#include "GameObject.h"
#include "RectTransform.h"
#include "ResourseManager.h"
#include "Asset/AssetRegistry.h"
#include "AssetSelectorGUI.h"
#include "UIText.h"

#include <imgui.h>

/**
 * @brief 設定値と確認専用値を登録し、InspectorとJSONで定義を共有する
 * @param owner 所有するゲームオブジェクト
 * @param updateOrder 更新順序
 * @param assetKey 初期画像のアセットキー
 */
Image::Image(GameObject* owner, const int& updateOrder, const std::string assetKey)
	: Component(owner, updateOrder)
{
	// 設定値の表示と永続化を同じ定義にまとめ、親クラスのPropertyにも追加する。
	RegisterColor4Property("Color", "Color", mColor, PropertyFlags::Serialize);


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
	if (FAILED(mShader.Create("Shader/UIVertexShader.hlsl", "Shader/UIPixelShader.hlsl", InputElementType::SPRITE)))
	{
		return;
	}
}

void Image::Start()
{
	rectTransform = mOwner->GetComponent<RectTransform>();
}

void Image::DrawUI(Renderer* renderer)
{
	if (!mShader.IsValid()) return;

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


/**
 * @brief 色未対応の旧JSONへ白を補い、読み込んだ色を頂点バッファ用の頂点カラーへ反映する
 * @param compJson 読込元のComponent設定
 */
void Image::LoadComponent(const nlohmann::json& compJson)
{
	if (compJson.contains("ImagePass"))
	{
		SetImage(compJson["ImagePass"].get<std::string>());
	}
	// 色未対応の旧シーンは白で読み込み、保存された色は既存の頂点カラーへ反映する。
	mColor = DirectX::SimpleMath::Color(1.0f, 1.0f, 1.0f, 1.0f);
	Component::LoadComponent(compJson);
	SetColor(mColor);
}

nlohmann::json Image::SaveComponent()
{
	auto compJson = Component::SaveComponent();
	compJson["ImagePass"] = currentImageKey;
	return compJson;
}

void Image::DebugComponent()
{
	//プルダウンで差し替え先の画像を選択出来るように
	std::string selectedImageKey = currentImageKey;
	if (AssetSelectorGUI::Draw(
		"ImageAll",
		selectedImageKey,
		AssetRegistry::GetInstance().GetSpriteMap()))
	{
		SetImage(selectedImageKey);
	}

	float selectedColor[4] = { mColor.x, mColor.y, mColor.z, mColor.w };
	if (ImGui::ColorEdit4("Color", selectedColor))
	{
		// 既存の頂点カラー経路へ編集値を反映し、テクスチャへのTintに使う。
		SetColor(DirectX::SimpleMath::Color(
			selectedColor[0],
			selectedColor[1],
			selectedColor[2],
			selectedColor[3]));
	}
}
