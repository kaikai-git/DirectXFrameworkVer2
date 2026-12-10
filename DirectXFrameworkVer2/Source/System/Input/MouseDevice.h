#pragma once

#include "IInputDevice.h"
#include "Property/EnumUtility.h"

//マウスからの入力を検知する
class MouseDevice : public IInputDevice
{
private:
	HWND mWindowHandle = nullptr;
	DirectX::XMFLOAT2 mPosition = { 0.0f, 0.0f };
	DirectX::XMFLOAT2 mPreviousPosition = { 0.0f, 0.0f };
	DirectX::XMFLOAT2 mMovementDelta = { 0.0f, 0.0f };		//現在のフレームで使用するマウス移動量
	DirectX::XMFLOAT2 mPendingMovementDelta = { 0.0f, 0.0f };	//次の更新まで蓄積するマウス移動量
	float mViewportWidth = 0.0f;
	float mViewportHeight = 0.0f;
	// MouseButton に値を足しても配列の大きさがずれないよう、要素数を enum の定義から求める。
	bool mButtonStates[EnumUtility::GetCount<MouseButton>()]{};
	bool mPreviousButtonStates[EnumUtility::GetCount<MouseButton>()]{};
	bool mHasFocus = false;
	float mWheelDelta = 0.0f;         //現在のフレームで使用するホイール回転量
	float mPendingWheelDelta = 0.0f;  //次の更新まで一時的に保持するホイール回転量
	static int GetButtonIndex(MouseButton button);
public:
	//Win32メッセージからホイール回転量を受け取る
	void HandleWindowMessage(UINT message, WPARAM wParam, LPARAM lParam);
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
	float GetWheelDelta() const { return mWheelDelta; }
};
