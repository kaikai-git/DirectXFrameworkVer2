#include "RectTransform.h"

RectTransform::RectTransform(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
	componentName = "RectTransform";
}


//RectTransformが持っている設定値から、UIを実際に画面のどこへ表示するかを計算する
UIRect RectTransform::ResolveRect(float screenWidth, float screenHeight) const
{
	//画面中央をUIの基準位置にする(1280×720なら、基準位置はanchorX = 640 anchorY = 360
	const float anchorX = screenWidth * 0.5f;
	const float anchorY = screenHeight * 0.5f;

	UIRect rect{};
	rect.width = mSize.x;
	rect.height = mSize.y;

	//描画時に必要なのは左上なので、サイズの半分を引く
	rect.left = anchorX + mAnchoredPosition.x - rect.width * mPivot.x;
	rect.top = anchorY + mAnchoredPosition.y - rect.height * mPivot.y;
	return rect;
}

void RectTransform::DebugComponent()
{
	float anchoredPosition[2] = { mAnchoredPosition.x, mAnchoredPosition.y };
	if (ImGui::DragFloat2("Anchored Position", anchoredPosition, 0.5f))
	{
		SetAnchoredPosition({ anchoredPosition[0], anchoredPosition[1] });
	}

	float size[2] = { mSize.x, mSize.y };
	if (ImGui::DragFloat2("Size", size, 0.5f, 0.0f, 10000.0f))
	{
		SetSize({ size[0], size[1] });
	}

	float pivot[2] = { mPivot.x, mPivot.y };
	if (ImGui::DragFloat2("Pivot", pivot, 0.01f, 0.0f, 1.0f))
	{
		SetPivot({ pivot[0], pivot[1] });
	}
}

void RectTransform::LoadComponent(const nlohmann::json& compJson)
{
	if (compJson.contains("AnchoredPosition"))
	{
		const auto& positionJson = compJson["AnchoredPosition"];
		SetAnchoredPosition({
			positionJson.value("x", mAnchoredPosition.x),
			positionJson.value("y", mAnchoredPosition.y)
		});
	}

	if (compJson.contains("Size"))
	{
		const auto& sizeJson = compJson["Size"];
		SetSize({
			sizeJson.value("x", mSize.x),
			sizeJson.value("y", mSize.y)
		});
	}

	if (compJson.contains("Pivot"))
	{
		const auto& pivotJson = compJson["Pivot"];
		SetPivot({
			pivotJson.value("x", mPivot.x),
			pivotJson.value("y", mPivot.y)
		});
	}
}

nlohmann::json RectTransform::SaveComponent()
{
	return
	{
		{ "Type", componentName },
		{ "AnchoredPosition", { { "x", mAnchoredPosition.x }, { "y", mAnchoredPosition.y } } },
		{ "Size", { { "x", mSize.x }, { "y", mSize.y } } },
		{ "Pivot", { { "x", mPivot.x }, { "y", mPivot.y } } }
	};
}
