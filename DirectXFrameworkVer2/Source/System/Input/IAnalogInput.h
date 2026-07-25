#pragma once
#include "SimpleMath.h"
class IAnalogInput
{
public:
    virtual float GetAxis(int code) const = 0;
    virtual DirectX::XMFLOAT2 GetVector2(int code) const = 0;
};
