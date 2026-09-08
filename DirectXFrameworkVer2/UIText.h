#pragma once
#include "Component.h"
#include "TextRenderer.h"
//UI用のテキストを表示する
class RectTransform;
class UIText : public Component
{

private:
	std::string mText = "Text";	//表示するテキスト

	TextTexture mTextTexture;
	TextRenderSettings mSettings;

	UINT mTextureWidth = 512;
	UINT mTextureHeight = 128;

	bool mTextDirty = true;

public:

	UIText(GameObject* owner, const int& updateOrder = 100);

	void Start() override;
	void DrawUI(Renderer* renderer) override;
	void SetText(const std::string text);
	void DebugComponent() override;
	void LoadComponent(const nlohmann::json& compJson) override;
	nlohmann::json SaveComponent() override;
};

