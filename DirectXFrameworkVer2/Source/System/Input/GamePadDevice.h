#pragma once
#include "IInputDevice.h"
class GamePadDevice : public IInputDevice
{

private:
	//コントローラー入力情報を保存する変数
	 XINPUT_STATE mControllerState; 
	 XINPUT_STATE mPrevControllerState;
public:
	enum class Parts
	{
		LeftStick,
		RightStick
	};
	void EnterDevice()override;
	void Update()override;
	void ExitDevice()override;
	bool HasAnyInput()const override;
	bool IsTriggered(const BindingType& code)const override;
	bool IsPressed(const BindingType& code)const override;
	bool IsReleased(const BindingType& code)const override;
	float AnalogCodeProcess(const BindingType& code)const;
	bool IsAnalog(const BindingType& code) const;
	float GetAxis(const BindingType& negativeCode, const BindingType& positiveCode) const;
	DirectX::XMFLOAT2  GetVector2(const BindingType& up, const BindingType& down, const BindingType& left, const BindingType& right)const override;
};

