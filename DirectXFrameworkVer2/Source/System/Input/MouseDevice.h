#pragma once

#include "IInputDevice.h"

//マウスからの入力を検知する
class MouseDevice : public IInputDevice
{
private:
	HWND mWindowHandle = nullptr;
	DirectX::XMFLOAT2 mPosition = { 0.0f, 0.0f };
	DirectX::XMFLOAT2 mPreviousPosition = { 0.0f, 0.0f };
	float mViewportWidth = 0.0f;
	float mViewportHeight = 0.0f;
	bool mButtonStates[3]{};
	bool mPreviousButtonStates[3]{};
	bool mHasFocus = false;
	static int GetButtonIndex(MouseButton button);
public:
	void EnterDevice() override;
	void Update() override;
	void ExitDevice() override;
	bool HasAnyInput() const override;
	bool IsTriggered(const BindingType& code) const override;
	bool IsPressed(const BindingType& code) const override;
	bool IsReleased(const BindingType& code) const override;
	float GetAxis(const BindingType& negativeCode, const BindingType& positiveCode) const override;
	DirectX::XMFLOAT2 GetVector2(
		const BindingType& up,
		const BindingType& down,
		const BindingType& left,
		const BindingType& right) const override;

	const DirectX::XMFLOAT2& GetPosition() const { return mPosition; }
	float GetViewportWidth() const { return mViewportWidth; }
	float GetViewportHeight() const { return mViewportHeight; }
	bool HasFocus() const { return mHasFocus; }
};
