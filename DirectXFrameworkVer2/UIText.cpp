#include "UIText.h"

UIText::UIText(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{

}


void UIText::Start()
{
}

void UIText::DrawUI(Renderer* renderer)
{
}

void UIText::SetText(const std::string text)
{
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
