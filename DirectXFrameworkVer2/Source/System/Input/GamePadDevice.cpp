#include "GamePadDevice.h"
#include <iostream>
#include <algorithm>
void GamePadDevice::EnterDevice()
{
}

void GamePadDevice::Update()
{
   controllerState_old = controllerState;
    XInputGetState(0, &controllerState);
}

void GamePadDevice::ExitDevice()
{
}

bool GamePadDevice::HasAnyInput() const
{
    const XINPUT_GAMEPAD& pad = controllerState.Gamepad;

    //ボタン
    if (pad.wButtons != 0)
    {
        //std::cout << "PressdC" << std::endl;
        return true;
    }

    //左スティック
    if (abs(pad.sThumbLX) > XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE ||
        abs(pad.sThumbLY) > XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE)
    {
       // std::cout << "PressdC" << std::endl;
        return true;
    }


    //右スティック
    if (abs(pad.sThumbRX) > XINPUT_GAMEPAD_RIGHT_THUMB_DEADZONE ||
        abs(pad.sThumbRY) > XINPUT_GAMEPAD_RIGHT_THUMB_DEADZONE)
    {
        //std::cout << "PressdC" << std::endl;
        return true;
    }


    //トリガー
    if (pad.bLeftTrigger > XINPUT_GAMEPAD_TRIGGER_THRESHOLD ||
        pad.bRightTrigger > XINPUT_GAMEPAD_TRIGGER_THRESHOLD)
    {
        //std::cout << "PressdC" << std::endl;
        return true;
    }


    return false;
}

bool GamePadDevice::IsTriggered(const BindingType& code) const
{
    if (!std::holds_alternative<GamePadButton>(code)) return false;

    int vk = static_cast<int>(std::get<GamePadButton>(code));

    return (controllerState.Gamepad.wButtons & vk) != 0 && (controllerState_old.Gamepad.wButtons & vk) == 0;
}

bool GamePadDevice::IsPressed(const BindingType& code) const
{
    if (!std::holds_alternative<GamePadButton>(code)) return false;

    int vk = static_cast<int>(std::get<GamePadButton>(code));
    return (controllerState.Gamepad.wButtons & vk) != 0;
}

bool GamePadDevice::IsReleased(const BindingType& code) const
{
    if (!std::holds_alternative<GamePadButton>(code)) return false;

    int vk = static_cast<int>(std::get<GamePadButton>(code));
    return (controllerState.Gamepad.wButtons & vk) == 0 && (controllerState_old.Gamepad.wButtons & vk) != 0;
}

float GamePadDevice::AnalogCodeProcess(const BindingType& code)const
{

    if (!std::holds_alternative<GamePadAnalogCode>(code))  return 0.0f;

    GamePadAnalogCode analog = std::get<GamePadAnalogCode>(code);
    GamePadAnalogCodeType analogType = GamePadAnalogCodeType::STICK;
    SHORT v = 0;
    SHORT dead = 0;

    switch (analog)
    {
        //スティック
    case GamePadAnalogCode::XINPUT_LEFT_STICK_X:
        v = controllerState.Gamepad.sThumbLX;

        dead = XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE;
        break;

    case GamePadAnalogCode::XINPUT_LEFT_STICK_Y:
        v = controllerState.Gamepad.sThumbLY;
        dead = XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE;
        break;

    case GamePadAnalogCode::XINPUT_RIGHT_STICK_X:
        v = controllerState.Gamepad.sThumbRX;
        dead = XINPUT_GAMEPAD_RIGHT_THUMB_DEADZONE;
        break;

    case GamePadAnalogCode::XINPUT_RIGHT_STICK_Y:
        v = controllerState.Gamepad.sThumbRY;
        dead = XINPUT_GAMEPAD_RIGHT_THUMB_DEADZONE;
        break;

        //トリガー
    case GamePadAnalogCode::XINPUT_LEFT_TRIGGER:
        v = controllerState.Gamepad.bLeftTrigger;
        dead = XINPUT_GAMEPAD_TRIGGER_THRESHOLD;
        analogType = GamePadAnalogCodeType::TRIGGER;


        break;

    case GamePadAnalogCode::XINPUT_RIGHT_TRIGGER:
        v = controllerState.Gamepad.bRightTrigger;
        dead = XINPUT_GAMEPAD_TRIGGER_THRESHOLD;
        analogType = GamePadAnalogCodeType::TRIGGER;

        break;

    default:
        v = 0;
        dead = 0;
        break;
    }


    // デッドゾーン
    if (std::abs(v) < dead)
    {
        return 0.0f;

    }

    if (analogType == GamePadAnalogCodeType::STICK)
    {
        float val = std::clamp(v / 32767.0f, -1.0f, 1.0f);

        return val;

    }
    else if (analogType == GamePadAnalogCodeType::TRIGGER)
    {
        return std::clamp(v / 255.0f, 0.0f, 1.0f);
    }

    return 0.0f;
}

bool GamePadDevice::IsAnalog(const BindingType& code) const
{
    return  std::holds_alternative<GamePadAnalogCode>(code);
}


float GamePadDevice::GetAxis(const BindingType&  negativeCode, const BindingType& positiveCode) const
{
    //同じスティック軸を正負両方へ割り当てた場合は、符号付きの値を一度だけ取得する
    if (negativeCode == positiveCode && IsAnalog(negativeCode))
    {
        const GamePadAnalogCode analogCode = std::get<GamePadAnalogCode>(negativeCode);
        const float analogValue = AnalogCodeProcess(negativeCode);

        //XInputのY軸は上が正だが、UIの上下軸は上を負として扱う
        if (analogCode == GamePadAnalogCode::XINPUT_LEFT_STICK_Y ||
            analogCode == GamePadAnalogCode::XINPUT_RIGHT_STICK_Y)
        {
            return -analogValue;
        }

        return analogValue;
    }

    const float negativeValue = IsAnalog(negativeCode)
        ? std::abs(AnalogCodeProcess(negativeCode))
        : (IsPressed(negativeCode) ? 1.0f : 0.0f);
    const float positiveValue = IsAnalog(positiveCode)
        ? std::abs(AnalogCodeProcess(positiveCode))
        : (IsPressed(positiveCode) ? 1.0f : 0.0f);

    return std::clamp(positiveValue - negativeValue, -1.0f, 1.0f);
}

DirectX::XMFLOAT2  GamePadDevice::GetVector2(const BindingType& up, const BindingType& down, const BindingType& left, const BindingType& right) const
{

    DirectX::XMFLOAT2 res = { 0.0f,0.0f };

    // スティックは同じ軸を正負両方向へ割り当てるため、符号付きの値を一度だけ取得する
    if (up == down && left == right && IsAnalog(up) && IsAnalog(left))
    {
        res.x = AnalogCodeProcess(left);
        res.y = AnalogCodeProcess(up);
        return res;
    }

    //取得したupがアナログだった時
    if (IsAnalog(up))
    {
        float v = abs(AnalogCodeProcess(up));
      
        res.y += v;
    }
    else
    {
        if (IsPressed(up))
        {
            res.y += 1.0f;
        }
    }
    //取得したdownがアナログだった時
    if (IsAnalog(down))
    {
        float v = abs(AnalogCodeProcess(down));
         res.y -= v;
        
    }
    else
    {
        if (IsPressed(down))
        {
            res.y -= 1.0f;
        }
    }

    //取得したleftがアナログだった時
    if (IsAnalog(left))
    {
        float v = abs(AnalogCodeProcess(left));
       
        res.x -= v;
    }
    else
    {
        if (IsPressed(left))
        {
            res.x -= 1.0f;
        }
    }

    //取得したrightがアナログだった時
    if (IsAnalog(right))
    {
        float v = abs(AnalogCodeProcess(right));
       
        res.x += v;
        
    }
    else
    {
        if (IsPressed(right))
        {
            res.x += 1.0f;
        }
    }
   

    return res;
}


