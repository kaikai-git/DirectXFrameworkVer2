#include "Button.h"

#include "GameObject.h"
#include "Image.h"
#include "InputAction.h"
#include "InputSystem.h"
#include "IPointerInput.h"
#include "RectTransform.h"

#include <utility>

namespace
{
	const char* ButtonStateToString(ButtonState state)
	{
		switch (state)
		{
		case ButtonState::NORMAL:
			return "Normal";
		case ButtonState::HOVERED:
			return "Hovered";
		case ButtonState::PRESSED:
			return "Pressed";
		case ButtonState::DISABLED:
			return "Disabled";
		default:
			return "Unknown";
		}
	}

	void LoadColor(
		const nlohmann::json& json,
		const char* key,
		DirectX::SimpleMath::Color& color)
	{
		if (!json.contains(key) || !json[key].is_array() || json[key].size() != 4)
		{
			return;
		}

		color.x = json[key][0].get<float>();
		color.y = json[key][1].get<float>();
		color.z = json[key][2].get<float>();
		color.w = json[key][3].get<float>();
	}

	nlohmann::json SaveColor(const DirectX::SimpleMath::Color& color)
	{
		return { color.x, color.y, color.z, color.w };
	}
}

Button* Button::sSelectedButton = nullptr;

Button::Button(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
	componentName = "Button";
}

Button::~Button()
{
	if (sSelectedButton == this)
	{
		sSelectedButton = nullptr;
	}
}

void Button::Start()
{
	mRectTransform = mOwner ? mOwner->GetComponent<RectTransform>() : nullptr;
	mImage = mOwner ? mOwner->GetComponent<Image>() : nullptr;
	ApplyVisualState();
}

void Button::Update(float)
{
	if (!GetEnable() || !mInteractable)
	{
		mPressedInside = false;
		SetState(ButtonState::DISABLED);
		return;
	}

	InputSystem* inputSystem = InputSystem::GetCurrent();
	const IPointerInput* pointer = inputSystem ? inputSystem->GetPointerInput() : nullptr;
	if (!mRectTransform || !pointer || !pointer->HasPointerFocus() ||
		pointer->GetPointerViewportWidth() <= 0.0f ||
		pointer->GetPointerViewportHeight() <= 0.0f)
	{
		mPressedInside = false;
		SetState(ButtonState::NORMAL);
		return;
	}

	const UIRect rect = mRectTransform->ResolveRect(
		pointer->GetPointerViewportWidth(),
		pointer->GetPointerViewportHeight());
	const DirectX::XMFLOAT2& mousePosition = pointer->GetPointerPosition();
	bool isPointerInside = rect.Contains(mousePosition.x, mousePosition.y);

	if (ImGui::GetCurrentContext() && ImGui::GetIO().WantCaptureMouse)
	{
		isPointerInside = false;
	}

	if (InputAction::Triggered(UI_CLICK) && isPointerInside)
	{
		mPressedInside = true;
		SetSelected(true);
	}

	const bool pointerReleased = InputAction::Released(UI_CLICK);
	const bool pointerClicked = pointerReleased && mPressedInside && isPointerInside;
	if (pointerReleased)
	{
		mPressedInside = false;
	}

	if (mPressedInside && InputAction::Pressed(UI_CLICK))
	{
		SetState(ButtonState::PRESSED);
	}
	else
	{
		SetState(isPointerInside ? ButtonState::HOVERED : ButtonState::NORMAL);
	}

	const bool submitClicked = GetSelected() && InputAction::Triggered(DECIDE);
	if (pointerClicked || submitClicked)
	{
		InvokeClick();
	}
}

void Button::AddOnClickListener(std::function<void()> listener)
{
	if (listener)
	{
		mOnClickListeners.emplace_back(std::move(listener));
	}
}

void Button::ClearOnClickListeners()
{
	mOnClickListeners.clear();
}

void Button::SetInteractable(bool interactable)
{
	mInteractable = interactable;
	if (!mInteractable)
	{
		mPressedInside = false;
		if (GetSelected())
		{
			SetSelected(false);
		}
		SetState(ButtonState::DISABLED);
	}
	else
	{
		SetState(ButtonState::NORMAL);
	}
}

void Button::SetSelected(bool selected)
{
	if (selected)
	{
		sSelectedButton = this;
	}
	else if (sSelectedButton == this)
	{
		sSelectedButton = nullptr;
	}
}

void Button::SetState(ButtonState state)
{
	if (mState == state)
	{
		return;
	}

	mState = state;
	ApplyVisualState();
}

void Button::ApplyVisualState()
{
	if (!mImage)
	{
		return;
	}

	switch (mState)
	{
	case ButtonState::NORMAL:
		mImage->SetColor(mNormalColor);
		break;
	case ButtonState::HOVERED:
		mImage->SetColor(mHoveredColor);
		break;
	case ButtonState::PRESSED:
		mImage->SetColor(mPressedColor);
		break;
	case ButtonState::DISABLED:
		mImage->SetColor(mDisabledColor);
		break;
	}
}

void Button::InvokeClick()
{
	++mDebugClickCount;
	for (const auto& listener : mOnClickListeners)
	{
		if (listener)
		{
			listener();
		}
	}
}

void Button::DebugComponent()
{
	bool interactable = mInteractable;
	if (ImGui::Checkbox("Interactable", &interactable))
	{
		SetInteractable(interactable);
	}

	bool selected = GetSelected();
	if (ImGui::Checkbox("Selected", &selected))
	{
		SetSelected(selected);
	}

	bool colorChanged = false;
	colorChanged |= ImGui::ColorEdit4("Normal Color", &mNormalColor.x);
	colorChanged |= ImGui::ColorEdit4("Hovered Color", &mHoveredColor.x);
	colorChanged |= ImGui::ColorEdit4("Pressed Color", &mPressedColor.x);
	colorChanged |= ImGui::ColorEdit4("Disabled Color", &mDisabledColor.x);
	if (colorChanged)
	{
		ApplyVisualState();
	}

	ImGui::Text("State: %s", ButtonStateToString(mState));
	ImGui::Text("Click Count: %d", mDebugClickCount);
}

void Button::LoadComponent(const nlohmann::json& compJson)
{
	LoadColor(compJson, "NormalColor", mNormalColor);
	LoadColor(compJson, "HoveredColor", mHoveredColor);
	LoadColor(compJson, "PressedColor", mPressedColor);
	LoadColor(compJson, "DisabledColor", mDisabledColor);
	SetInteractable(compJson.value("Interactable", mInteractable));
}

nlohmann::json Button::SaveComponent()
{
	return
	{
		{ "Type", componentName },
		{ "Interactable", mInteractable },
		{ "NormalColor", SaveColor(mNormalColor) },
		{ "HoveredColor", SaveColor(mHoveredColor) },
		{ "PressedColor", SaveColor(mPressedColor) },
		{ "DisabledColor", SaveColor(mDisabledColor) }
	};
}
