#pragma once
#include <unordered_map>
#include "IInputDevice.h"
#include <memory>

class IPointerInput;

enum class DeviceType
{
	GamePad,
	KeyboardMouse,

};
class InputSystem
{
private:
	static InputSystem* sInstance;
	static DeviceType sCurrentDeviceType;// = DeviceType::GamePad;
	std::unordered_map<DeviceType, std::unique_ptr<IInputDevice>>mDevice;
	IPointerInput* mPointerInput = nullptr;
	void ChangeDevice(DeviceType newDeviceType);

public:

	void Init();
	void Update();
	void Uninit();
	//ウィンドウが受け取った入力メッセージを対応する入力デバイスへ渡す
	void ProcessWindowMessage(HWND windowHandle, UINT message, WPARAM wParam, LPARAM lParam);

	static InputSystem* GetCurrent() { return sInstance; }
	static DeviceType GetActiveDevice() { return sCurrentDeviceType; }
	const IPointerInput* GetPointerInput() const { return mPointerInput; }
	IInputDevice* GetDevice(DeviceType deviceType) const 
	{
		auto it = mDevice.find(deviceType);
		return (it != mDevice.end()) ? it->second.get() : nullptr;
	}
};

