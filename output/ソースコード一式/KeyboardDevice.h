#pragma once
#include "IInputDevice.h"


class KeyboardDevice : public IInputDevice
{

private:
	//キー入力情報を保存する変数
	BYTE mKeyState[256];
	BYTE mPrevKeyState[256];
public:
	void EnterDevice()override;
	void Update()override;
	void ExitDevice()override;
	bool HasAnyInput()const override;
	bool IsTriggered(const BindingType& code)const override;
	bool IsPressed(const BindingType& code)const override;
	bool IsReleased(const BindingType& code)const override;
	float GetAxis(const BindingType& negativeCode, const BindingType& positiveCode) const override;
	DirectX::XMFLOAT2  GetVector2(const BindingType& up, const BindingType& down, const BindingType& left, const BindingType& right)const override;
};

