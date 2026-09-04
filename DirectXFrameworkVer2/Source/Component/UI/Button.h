#pragma once

#include "Component.h"
#include <SimpleMath.h>

#include <functional>
#include <vector>

class Image;
class RectTransform;

enum class ButtonState
{
	NORMAL,
	HOVERED,
	PRESSED,
	DISABLED
};

class Button : public Component
{
private:
	static Button* sSelectedButton;

	RectTransform* mRectTransform = nullptr;
	Image* mImage = nullptr;
	ButtonState mState = ButtonState::NORMAL;
	bool mInteractable = true;
	bool mPressedInside = false;
	int mDebugClickCount = 0;

	DirectX::SimpleMath::Color mNormalColor = { 1.0f, 1.0f, 1.0f, 1.0f };
	DirectX::SimpleMath::Color mHoveredColor = { 0.85f, 0.85f, 0.85f, 1.0f };
	DirectX::SimpleMath::Color mPressedColor = { 0.65f, 0.65f, 0.65f, 1.0f };
	DirectX::SimpleMath::Color mDisabledColor = { 0.5f, 0.5f, 0.5f, 0.5f };
	std::vector<std::function<void()>> mOnClickListeners;

	void SetState(ButtonState state);
	void ApplyVisualState();
	void InvokeClick();

public:
	Button(GameObject* owner, const int& updateOrder = 200);
	~Button() override;

	void Start() override;
	void Update(float deltaTime) override;
	void DebugComponent() override;
	void LoadComponent(const nlohmann::json& compJson) override;
	nlohmann::json SaveComponent() override;

	void AddOnClickListener(std::function<void()> listener);
	void ClearOnClickListeners();
	void SetInteractable(bool interactable);
	bool GetInteractable() const { return mInteractable; }
	ButtonState GetState() const { return mState; }
	void SetSelected(bool selected);
	bool GetSelected() const { return sSelectedButton == this; }
};
