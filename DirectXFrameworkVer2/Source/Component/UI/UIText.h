#pragma once
#include "Component.h"
#include "System/Render/Text/TextRenderer.h"
#include "VertexTypes.h"
#include "VertexBuffer.h"
#include "IndexBuffer.h"
#include "Shader.h"
#include <SimpleMath.h>
#include <vector>
//UI用のテキストを表示する
class RectTransform;
class UIText : public Component
{
	DECLARE_COMPONENT(UIText)


private:
	std::vector<Vertex2D> mVertices;
	std::vector<unsigned short> mIndices;

	// Imageと同じUI用の四角形を使い、文字テクスチャを表示する。
	VertexBuffer<Vertex2D> mVertexBuffer;
	IndexBuffer mIndexBuffer;
	Shader mShader;

	std::string mText = "Text";	//表示するテキスト

	TextTexture mTextTexture;
	TextRenderSettings mSettings;

	UINT mTextureWidth = 0;
	UINT mTextureHeight = 0;

	bool mTextDirty = true;

public:

	UIText(GameObject* owner, const int& updateOrder = 100);

	void DrawUI(Renderer* renderer) override;
	void SetText(const std::string text);
	const std::string& GetText() const { return mText; }
	void SetFontFamily(const std::string fontFamily);
	/**
	 * @brief 文字テクスチャを作り直さずに文字全体の不透明度を変える
	 * @param opacity 不透明度（0～1）
	 */
	void SetOpacity(float opacity);
	float GetOpacity() const { return mVertices[0].color.w; }
	void DebugComponent() override;
	void LoadComponent(const nlohmann::json& compJson) override;
	nlohmann::json SaveComponent() override;
};

