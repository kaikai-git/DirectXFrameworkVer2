#include "KeyboardDevice.h"
#include <iostream>


void KeyboardDevice::EnterDevice()
{

}

void KeyboardDevice::Update()
{
    //1フレーム前の入力を記録しておく
    for (int i = 0; i < 256; i++) 
    {
      mPrevKeyState[i] = mKeyState[i];
    }

    //キー入力を更新
    BOOL hr = GetKeyboardState(mKeyState);
}

void KeyboardDevice::ExitDevice()
{

}

bool KeyboardDevice::HasAnyInput() const
{
    static SHORT prev[256]{};

    for (int key = 0; key < 256; ++key)
    {
        SHORT now = GetAsyncKeyState(key);

        bool trigger = (now & 0x8000) && !(prev[key] & 0x8000);
        prev[key] = now;

        if (trigger)
        {
            return true;

        }
    }
    return false;
}

bool KeyboardDevice::IsTriggered(const BindingType& code) const
{
    if (!std::holds_alternative<KeyCode>(code)) return false;

    int vk = static_cast<int>(std::get<KeyCode>(code));

    return (mKeyState[vk] & 0x80) && !(mPrevKeyState[vk] & 0x80);
}

bool KeyboardDevice::IsPressed(const BindingType& code) const
{
    if (!std::holds_alternative<KeyCode>(code)) return false;   //型がkeycodeか判別

    int vk = static_cast<int>(std::get<KeyCode>(code));

    return   mKeyState[vk] & 0x80;
}

bool KeyboardDevice::IsReleased(const BindingType& code) const
{
    if (!std::holds_alternative<KeyCode>(code)) return false;

    int vk = static_cast<int>(std::get<KeyCode>(code));

    return !(mKeyState[vk] & 0x80) && (mPrevKeyState[vk] & 0x80);;
}

float KeyboardDevice::GetAxis(const BindingType& negativeCode, const BindingType& positiveCode) const
{
    if (IsPressed(positiveCode)&&IsPressed(negativeCode)) return 0.0f;
    if (IsPressed(positiveCode)) return 1.0f;
    if (IsPressed(negativeCode)) return -1.0f;
    return 0.0f;
}


DirectX::XMFLOAT2  KeyboardDevice::GetVector2(const BindingType& up, const BindingType& down, const BindingType& left, const  BindingType& right) const
{

    DirectX::XMFLOAT2 res = {0.0f,0.0f};
  
    if (IsPressed(up))res.y = 1.0f;
    if (IsPressed(down))res.y = -1.0f;
    if (IsPressed(right))res.x = 1.0f;
    if (IsPressed(left))res.x = -1.0f;

    if (IsPressed(up) && IsPressed(down)) res.y = 0.0f;
    if (IsPressed(left) && IsPressed(right)) res.x = 0.0f;

  

    return res;
}
