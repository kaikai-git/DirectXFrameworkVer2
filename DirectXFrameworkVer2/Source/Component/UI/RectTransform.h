#pragma once

#include "Component.h"
#include <SimpleMath.h>
#include <algorithm>

struct UIRect
{
	float left = 0.0f;	// 左端のX座標
	float top = 0.0f;	//上端のY座標
	float width = 0.0f;	// 横幅
	float height = 0.0f;// 高さ

	//マウスの検知判定用
	bool Contains(float x, float y) const
	{
		return x >= left && x <= left + width && y >= top && y <= top + height;
	}
};

class RectTransform : public Component
{
	DECLARE_COMPONENT(RectTransform)

private:
	DirectX::SimpleMath::Vector2 mAnchoredPosition =
		DirectX::SimpleMath::Vector2::Zero;
	DirectX::SimpleMath::Vector2 mSize =
		DirectX::SimpleMath::Vector2(100.0f, 100.0f);
	DirectX::SimpleMath::Vector2 mPivot =
		DirectX::SimpleMath::Vector2(0.5f, 0.5f);

public:
	RectTransform(GameObject* owner, const int& updateOrder = 1);
	const DirectX::SimpleMath::Vector2& GetAnchoredPosition() const
	{
		return mAnchoredPosition;
	}
	void SetAnchoredPosition(const DirectX::SimpleMath::Vector2& position)
	{
		mAnchoredPosition = position;
	}

	const DirectX::SimpleMath::Vector2& GetSize() const
	{
		return mSize;
	}
	void SetSize(const DirectX::SimpleMath::Vector2& size)
	{
		mSize.x = (std::max)(size.x, 0.0f);
		mSize.y = (std::max)(size.y, 0.0f);
	}

	const DirectX::SimpleMath::Vector2& GetPivot() const
	{
		return mPivot;
	}
	void SetPivot(const DirectX::SimpleMath::Vector2& pivot)
	{
		mPivot.x = std::clamp(pivot.x, 0.0f, 1.0f);
		mPivot.y = std::clamp(pivot.y, 0.0f, 1.0f);
	}

	UIRect ResolveRect(float screenWidth, float screenHeight) const;
	void DebugComponent() override;
	void LoadComponent(const nlohmann::json& compJson) override;
	nlohmann::json SaveComponent() override;
};
