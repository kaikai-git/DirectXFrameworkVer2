#include "UIText.h"

UIText::UIText(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
	componentName = "UIText";
}


void UIText::Start()
{
}

void UIText::DrawUI(Renderer* renderer)
{
}

void UIText::SetText(const std::string text)
{
    if (mText == text)
    {
        return;
    }

    mText = text;
    mTextDirty = true;
}

void UIText::DebugComponent()
{
}

void UIText::LoadComponent(const nlohmann::json& compJson)
{
}

nlohmann::json UIText::SaveComponent()
{
	return nlohmann::json();
}
