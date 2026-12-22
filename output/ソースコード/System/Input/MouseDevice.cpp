#include "MouseDevice.h"
#include "Physics/MathUtility.h"
#include "WindowManager.h"

#include <algorithm>
#include <cmath>

namespace
{
	// ボタンの数を手書きすると MouseButton に値を足したときにずれるため、enum の定義から求める。
	constexpr int MouseButtonCount = static_cast<int>(EnumUtility::GetCount<MouseButton>());

	int GetVirtualKey(MouseButton button)
	{
		switch (button)
		{
		case MouseButton::Left:
			return VK_LBUTTON;
		case MouseButton::Right:
			return VK_RBUTTON;
		case MouseButton::Middle:
			return VK_MBUTTON;
		default:
			return 0;
		}
	}
}

void MouseDevice::HandleWindowMessage(UINT message, WPARAM wParam, LPARAM lParam)
{
	//ホイールは現在状態をポーリングできないため、メッセージ到着時に回転量を蓄積する
	if (message == WM_MOUSEWHEEL)
	{
		mPendingWheelDelta += static_cast<float>(GET_WHEEL_DELTA_WPARAM(wParam)) /
			static_cast<float>(WHEEL_DELTA);
	}
	else if (message == WM_INPUT)
	{
		//画面端でも回転を継続できるよう、OSカーソル座標ではなく生の移動量を取得する
		RAWINPUT rawInput{};
		UINT rawInputSize = sizeof(rawInput);
		const UINT readSize = GetRawInputData(
			reinterpret_cast<HRAWINPUT>(lParam),
			RID_INPUT,
			&rawInput,
			&rawInputSize,
			sizeof(RAWINPUTHEADER));

		if (readSize == rawInputSize && rawInput.header.dwType == RIM_TYPEMOUSE)
		{
			mPendingMovementDelta.x += static_cast<float>(rawInput.data.mouse.lLastX);
			mPendingMovementDelta.y += static_cast<float>(rawInput.data.mouse.lLastY);
		}
	}
}

void MouseDevice::EnterDevice()
{
	//フォーカス中のウィンドウへマウスの生入力を送る
	RAWINPUTDEVICE mouseDevice{};
	mouseDevice.usUsagePage = 0x01;
	mouseDevice.usUsage = 0x02;
	mouseDevice.dwFlags = 0;
	mouseDevice.hwndTarget = nullptr;
	RegisterRawInputDevices(&mouseDevice, 1, sizeof(mouseDevice));
}

void MouseDevice::Update()
{
	//前フレーム後に届いた回転量を今回の入力値として確定する
	mWheelDelta = mPendingWheelDelta;
	mPendingWheelDelta = 0.0f;
	mMovementDelta = mPendingMovementDelta;
	mPendingMovementDelta = { 0.0f, 0.0f };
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
		mWheelDelta = 0.0f;
		mMovementDelta = { 0.0f, 0.0f };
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

	for (const MouseButton button : EnumUtility::GetValues<MouseButton>())
	{
		mButtonStates[static_cast<std::size_t>(button)] = (GetAsyncKeyState(GetVirtualKey(button)) & 0x8000) != 0;
	}
}

void MouseDevice::ExitDevice()
{
	mMovementDelta = { 0.0f, 0.0f };
	mPendingMovementDelta = { 0.0f, 0.0f };
}

bool MouseDevice::HasAnyInput() const
{
	if (std::fabs(mWheelDelta) > MathUtility::ZeroEpsilon ||
		std::fabs(mMovementDelta.x) > MathUtility::ZeroEpsilon ||
		std::fabs(mMovementDelta.y) > MathUtility::ZeroEpsilon)
	{
		return true;
	}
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

float MouseDevice::GetAxis(const BindingType& negativeCode, const BindingType& positiveCode) const
{
	if (negativeCode == positiveCode &&
		std::holds_alternative<MouseAxis>(negativeCode) &&
		std::holds_alternative<MouseAxis>(positiveCode))
	{
		switch (std::get<MouseAxis>(negativeCode))
		{
		case MouseAxis::Wheel:
			return mWheelDelta;
		case MouseAxis::MoveX:
			return mMovementDelta.x;
		case MouseAxis::MoveY:
			//ほかの視点入力と同様に、上方向を正として返す
			return -mMovementDelta.y;
		default:
			return 0.0f;
		}
	}
	return 0.0f;
}

DirectX::XMFLOAT2 MouseDevice::GetVector2(
	const BindingType& up,
	const BindingType& down,
	const BindingType& left,
	const BindingType& right) const
{
	if (!std::holds_alternative<MouseAxis>(up) ||
		!std::holds_alternative<MouseAxis>(down) ||
		!std::holds_alternative<MouseAxis>(left) ||
		!std::holds_alternative<MouseAxis>(right))
	{
		return { 0.0f, 0.0f };
	}

	return
	{
		GetAxis(left, right),
		GetAxis(up, down)
	};
}

int MouseDevice::GetButtonIndex(MouseButton button)
{
	const int index = static_cast<int>(button);
	return index >= 0 && index < MouseButtonCount ? index : -1;
}
