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
	std::string currentImageKey;
	std::shared_ptr<Texture> mTexture;
	RectTransform* rectTransform = nullptr;
public:
	Image(GameObject* owner, const int& updateOrder = 100, const std::string assetKey = "Default");

	void Start() override;
	void DrawUI(Renderer* renderer) override;
	void SetImage(const std::string& imageKey);
	void SetColor(const DirectX::SimpleMath::Color& color);
	const DirectX::SimpleMath::Color& GetColor() const { return mColor; }
	void DebugComponent() override;
	void LoadComponent(const nlohmann::json& compJson) override;
	nlohmann::json SaveComponent() override;
};
