#pragma once

#include "Component.h"
#include "VertexTypes.h"
#include "System/Render/UI/UIDefine.h"
#include "VertexBuffer.h"
#include "IndexBuffer.h"
#include "Shader.h"
#include <SimpleMath.h>

#include <vector>
#include <memory>
#include "Texture.h"

class RectTransform;
//UIで使用する画像表示用コンポーネント
class Image : public Component
{
	DECLARE_COMPONENT(Image)

private:
	std::vector<Vertex2D> mVertices;
	std::vector<unsigned short> mIndices;

	VertexBuffer<Vertex2D> mVertexBuffer;
	IndexBuffer mIndexBuffer;
	Shader mShader;

	DirectX::SimpleMath::Color mColor = DirectX::SimpleMath::Color(1.0f, 1.0f, 1.0f, 1.0f);
	std::string mCurrentImageKey;
	std::shared_ptr<Texture> mTexture;

	// 円形の残量表示。実行時の表示状態なのでシーンには保存しない
	float mRadialFill = 1.0f;										//描く割合（0～1）。1なら通常の画像として描く
	Shader mRadialFillShader;										//割合に応じて画像を欠けさせるシェーダー
	Microsoft::WRL::ComPtr<ID3D11Buffer> mRadialFillBuffer;			//割合を渡す定数バッファ
	bool mHasTriedRadialFillResources = false;						//円形表示の資源の作成を試みたか

	/**
	 * @brief 円形表示のシェーダーと定数バッファを最初の使用時に一度だけ作成する
	 * @return 円形表示で描画できる場合はtrue
	 */
	bool EnsureRadialFillResources();
public:
	Image(GameObject* owner, const int& updateOrder = 100, const std::string assetKey = "Default");

	void DrawUI(Renderer* renderer) override;
	void SetImage(const std::string& imageKey);
	void SetColor(const DirectX::SimpleMath::Color& color);
	const DirectX::SimpleMath::Color& GetColor() const { return mColor; }
	/**
	 * @brief 画像の中心を基準に、6時の位置から時計回りに指定の割合だけ描くようにする
	 * @param ratio 描く割合（0～1）。1で通常の表示、0で何も描かない
	 */
	void SetRadialFill(float ratio);
	float GetRadialFill() const { return mRadialFill; }
	void DebugComponent() override;
	void LoadComponent(const nlohmann::json& compJson) override;
	nlohmann::json SaveComponent() override;
};
