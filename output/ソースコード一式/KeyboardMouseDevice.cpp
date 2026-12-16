#include "KeyboardMouseDevice.h"

void KeyboardMouseDevice::HandleWindowMessage(UINT message, WPARAM wParam, LPARAM lParam)
{
	//ホイールなどポーリングできないマウス入力をMouseDeviceへ通知する
	mMouse.HandleWindowMessage(message, wParam, lParam);
}

void KeyboardMouseDevice::EnterDevice()
{
	// キーボード・マウスが有効なデバイスになったとき、両方の入力受付を開始する。
	mKeyboard.EnterDevice();
	mMouse.EnterDevice();
}

void KeyboardMouseDevice::Update()
{
	// 現在と直前の入力状態を同期するため、両方のデバイスを毎フレーム更新する。
	mKeyboard.Update();
	mMouse.Update();
}

void KeyboardMouseDevice::ExitDevice()
{
	// デバイス切り替え後に古い入力が残らないよう、両方の入力状態を解除する。
	mKeyboard.ExitDevice();
	mMouse.ExitDevice();
}

bool KeyboardMouseDevice::HasAnyInput() const
{
	// InputSystemがキーボードとマウスの操作を1種類のデバイス入力として検出するために使う。
	return mKeyboard.HasAnyInput() || mMouse.HasAnyInput();
}

bool KeyboardMouseDevice::IsTriggered(const BindingType& code) const
{
	// マウスボタンならMouseDeviceへ、それ以外の入力ならKeyboardDeviceへ問い合わせる。
	if (std::holds_alternative<MouseButton>(code))
	{
		return mMouse.IsTriggered(code);
	}

	return mKeyboard.IsTriggered(code);
}

bool KeyboardMouseDevice::IsPressed(const BindingType& code) const
{
	// BindingTypeに格納されている入力の種類によって問い合わせ先を振り分ける。
	if (std::holds_alternative<MouseButton>(code))
	{
		return mMouse.IsPressed(code);
	}

	return mKeyboard.IsPressed(code);
}

bool KeyboardMouseDevice::IsReleased(const BindingType& code) const
{
	// BindingTypeに格納されている入力の種類によって問い合わせ先を振り分ける。
	if (std::holds_alternative<MouseButton>(code))
	{
		return mMouse.IsReleased(code);
	}

	return mKeyboard.IsReleased(code);
}

float KeyboardMouseDevice::GetAxis(
	const BindingType& negativeCode,
	const BindingType& positiveCode) const
{
	if (std::holds_alternative<MouseAxis>(negativeCode) ||
		std::holds_alternative<MouseAxis>(positiveCode))
	{
		return mMouse.GetAxis(negativeCode, positiveCode);
	}
	return mKeyboard.GetAxis(negativeCode, positiveCode);
}

DirectX::XMFLOAT2 KeyboardMouseDevice::GetVector2(
	const BindingType& up,
	const BindingType& down,
	const BindingType& left,
	const BindingType& right) const
{
	if (std::holds_alternative<MouseAxis>(up) ||
		std::holds_alternative<MouseAxis>(down) ||
		std::holds_alternative<MouseAxis>(left) ||
		std::holds_alternative<MouseAxis>(right))
	{
		return mMouse.GetVector2(up, down, left, right);
	}

	return mKeyboard.GetVector2(up, down, left, right);
}
