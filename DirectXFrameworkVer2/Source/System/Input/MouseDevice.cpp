#include "MouseDevice.h"
#include "WindowManager.h"

#include <algorithm>

namespace
{
	constexpr int MouseButtonCount = 3;

	int GetVirtualKey(MouseButton button)
	{
		switch (button)
		{
		case MouseButton::LEFT:
			return VK_LBUTTON;
		case MouseButton::RIGHT:
			return VK_RBUTTON;
		case MouseButton::MIDDLE:
			return VK_MBUTTON;
		default:
			return 0;
		}
	}
}

void MouseDevice::EnterDevice()
{
}

void MouseDevice::Update()
{
	mPreviousPosition = mPosition;
	for (int index = 0; index < MouseButtonCount; ++index)
	{
		mPreviousButtonStates[index] = mButtonStates[index];
		mButtonStates[index] = false;
	}

	WindowManager* focusedWindow = WindowManager::GetFocusedWindow();
	mHasFocus = focusedWindow != nullptr;

	if (!mHasFocus)
	{
		mWindowHandle = nullptr;
		mViewportWidth = 0.0f;
		mViewportHeight = 0.0f;
		return;
	}

	mWindowHandle = focusedWindow->GetWindowHandle();
	Renderer& renderer = focusedWindow->GetRenderer();
	mViewportWidth = static_cast<float>(renderer.GetWidth());
	mViewportHeight = static_cast<float>(renderer.GetHeight());

	POINT cursorPosition{};
	if (GetCursorPos(&cursorPosition) && ScreenToClient(mWindowHandle, &cursorPosition))
	{
		RECT clientRect{};
		if (GetClientRect(mWindowHandle, &clientRect))
		{
			const float clientWidth = static_cast<float>(clientRect.right - clientRect.left);
			const float clientHeight = static_cast<float>(clientRect.bottom - clientRect.top);
			if (clientWidth > 0.0f && clientHeight > 0.0f)
			{
				mPosition.x = static_cast<float>(cursorPosition.x) * mViewportWidth / clientWidth;
				mPosition.y = static_cast<float>(cursorPosition.y) * mViewportHeight / clientHeight;
			}
		}
	}

	for (int index = 0; index < MouseButtonCount; ++index)
	{
		const MouseButton button = static_cast<MouseButton>(index);
		mButtonStates[index] = (GetAsyncKeyState(GetVirtualKey(button)) & 0x8000) != 0;
	}
}

void MouseDevice::ExitDevice()
{
}

bool MouseDevice::HasAnyInput() const
{
	for (int index = 0; index < MouseButtonCount; ++index)
	{
		if (mButtonStates[index] != mPreviousButtonStates[index])
		{
			return true;
		}
	}

	return mHasFocus &&
		(mPosition.x != mPreviousPosition.x || mPosition.y != mPreviousPosition.y);
}

bool MouseDevice::IsTriggered(const BindingType& code) const
{
	if (!std::holds_alternative<MouseButton>(code))
	{
		return false;
	}

	const int index = GetButtonIndex(std::get<MouseButton>(code));
	return index >= 0 && mButtonStates[index] && !mPreviousButtonStates[index];
}

bool MouseDevice::IsPressed(const BindingType& code) const
{
	if (!std::holds_alternative<MouseButton>(code))
	{
		return false;
	}

	const int index = GetButtonIndex(std::get<MouseButton>(code));
	return index >= 0 && mButtonStates[index];
}

bool MouseDevice::IsReleased(const BindingType& code) const
{
	if (!std::holds_alternative<MouseButton>(code))
	{
		return false;
	}

	const int index = GetButtonIndex(std::get<MouseButton>(code));
	return index >= 0 && !mButtonStates[index] && mPreviousButtonStates[index];
}

float MouseDevice::GetAxis(const BindingType&, const BindingType&) const
{
	return 0.0f;
}

DirectX::XMFLOAT2 MouseDevice::GetVector2(
	const BindingType&,
	const BindingType&,
	const BindingType&,
	const BindingType&) const
{
	return { 0.0f, 0.0f };
}

int MouseDevice::GetButtonIndex(MouseButton button)
{
	const int index = static_cast<int>(button);
	return index >= 0 && index < MouseButtonCount ? index : -1;
}
