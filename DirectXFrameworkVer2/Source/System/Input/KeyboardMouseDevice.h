#pragma once

#include "IInputDevice.h"
#include "IPointerInput.h"
#include "KeyboardDevice.h"
#include "MouseDevice.h"

//キーボードとマウスを1つの入力デバイスとして扱うクラス
//IInputDeviceからアクション入力を提供し、IPointerInputからUI用のポインター情報を提供する
class KeyboardMouseDevice : public IInputDevice, public IPointerInput
{
private:
	
	KeyboardDevice mKeyboard;// キーボードのキー入力と軸入力を管理する
	MouseDevice mMouse;		// マウスボタン、ポインター座標、ビューポートサイズ、フォーカス状態を管理する

public:
	//Win32の入力メッセージをマウス入力へ渡す
	void HandleWindowMessage(UINT message, WPARAM wParam, LPARAM lParam);

	// MouseDevice自体を外部へ公開せず、ポインター情報の取得処理だけを委譲する。
	const DirectX::XMFLOAT2& GetPointerPosition() const override
	{
		return mMouse.GetPosition();
	}
	float GetPointerViewportWidth() const override
	{
		return mMouse.GetViewportWidth();
	}
	float GetPointerViewportHeight() const override
	{
		return mMouse.GetViewportHeight();
	}
	bool HasPointerFocus() const override
	{
		return mMouse.HasFocus();
	}

	// IInputDeviceのライフサイクル処理。キーボードとマウスをまとめて制御する
	void EnterDevice() override;
	void Update() override;
	void ExitDevice() override;

	// キーボードまたはマウスのどちらかに入力があればtrueを返す
	bool HasAnyInput() const override;

	// バインドされた入力の種類に応じて、対応するデバイスへ入力判定を振り分ける
	bool IsTriggered(const BindingType& code) const override;
	bool IsPressed(const BindingType& code) const override;
	bool IsReleased(const BindingType& code) const override;

	// 現在の軸入力と方向ベクトル入力はキーボード入力として処理する
	float GetAxis(const BindingType& negativeCode, const BindingType& positiveCode) const override;
	DirectX::XMFLOAT2 GetVector2(
		const BindingType& up,
		const BindingType& down,
		const BindingType& left,
		const BindingType& right) const override;
};
