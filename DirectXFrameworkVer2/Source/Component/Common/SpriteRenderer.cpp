#include "SpriteRenderer.h"
#include "Transform.h"
#include "GameObject.h"
#include <iostream>
#include "ResourceManager.h"
#include "Renderer.h"
#include "Asset/AssetRegistry.h"
#include "AssetSelectorGUI.h"
#include "SpriteQuadRenderer.h"

/**
 * @brief 表示する画像を読み込む
 *
 * 四角形とShaderはSpriteQuadRendererが共有して持つため、インスタンスごとには作成しない。
 * @param owner 所有するGameObject
 * @param updateOrder 更新順序
 * @param assetKey 表示する画像のスプライトキー
 */
SpriteRenderer::SpriteRenderer(GameObject* owner, const int& updateOrder, const std::string assetKey)
	: Component(owner, updateOrder)
{

	// キーを保存しておく（デバッグUIで使うため）
	mCurrentSpriteKey = assetKey;

	// マップから実際のパスを取得してロードする
	std::string filePath = AssetRegistry::GetInstance().GetSpritePath(assetKey);

	if (filePath != "")
	{
		mTexture = ResourceManager::LoadTexture(filePath);

	}
}

SpriteRenderer::~SpriteRenderer()
{
	mSrv.Reset(); // 明示的にSRVを解放
}

void SpriteRenderer::StartRuntime()
{
}

void SpriteRenderer::Draw(Renderer* renderer)
{
	// Transform がなければ単位行列を使用し、あれば親子合成済みワールド行列をそのまま使う。
	// 画像が無い場合の前の画像の解除は、SpriteQuadRenderer側で行う。
	const Matrix world = mTransform ? mTransform->GetMutableWorldMatrix() : Matrix::Identity;
	SpriteQuadRenderer::Draw(renderer, mTexture.get(), world);
}

//画像を差し替え
void SpriteRenderer::SetSprite(const std::string& spriteKey)
{
	// キーを保存しておく（デバッグUIで使うため）
	mCurrentSpriteKey = spriteKey;

	// マップから実際のパスを取得してロードする
	std::string filePath = AssetRegistry::GetInstance().GetSpritePath(spriteKey);

	mTexture = ResourceManager::LoadTexture(filePath);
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

	compJson["SpritePass"] = mCurrentSpriteKey;

	return compJson;
}

void SpriteRenderer::DebugComponent()
{
	//プルダウンで差し替え先の画像を選択出来るように
	std::string selectedSpriteKey = mCurrentSpriteKey;
	if (AssetSelectorGUI::Draw(
		"SpriteAll",
		selectedSpriteKey,
		AssetRegistry::GetInstance().GetSpriteMap()))
	{
		SetSprite(selectedSpriteKey);
	}
}
