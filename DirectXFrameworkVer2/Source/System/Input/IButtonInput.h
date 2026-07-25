#pragma once
class IButtonInput
{
public:
    virtual bool IsPressed(int code)   const = 0;
    virtual bool IsTriggered(int code) const = 0;
    virtual bool IsReleased(int code)  const = 0;
};
