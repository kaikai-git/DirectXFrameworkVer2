#pragma once
#include <d3d11.h>  // DirectX11を使うためのヘッダーファイル
#include <DirectXMath.h> // DirextXの数学関連のヘッダーファイル
#include <Xinput.h> //XInputを使うためのヘッダーファイル
#pragma comment (lib, "xinput.lib") //XInputを使うために必要
#include "Mapping.h"

class IInputDevice
{
public:

	virtual void EnterDevice() = 0;
	virtual void Update() = 0;
	virtual void ExitDevice() = 0;
	virtual bool HasAnyInput() const = 0;
	virtual bool IsTriggered(const BindingType& code)const = 0;
	virtual bool IsPressed(const BindingType& code)const = 0;
	virtual bool IsReleased(const BindingType& code)const = 0;

	virtual float GetAxis(const BindingType& negativeCode, const BindingType& positiveCode) const = 0;
	virtual DirectX::XMFLOAT2 GetVector2(const BindingType& up, const BindingType& down, const BindingType& left, const BindingType& right)const = 0;
};

