#pragma once
#include <unordered_map>
#include "IInputDevice.h"
#include <memory>

class IPointerInput;

enum DeviceType
{
	GAME_PAD,
	KEYBOARD_MOUSE,

};
class InputSystem
{
private:
	static InputSystem* instance;
	static DeviceType currentDeviceType;// = GAME_PAD;
	std::unordered_map<DeviceType, std::unique_ptr<IInputDevice>>device;
	IPointerInput* pointerInput = nullptr;
	void ChangeDevice(DeviceType newDeviceType);

public:

	void Init();
	void Update();
	void Uninit();
	//ウィンドウが受け取った入力メッセージを対応する入力デバイスへ渡す
	void ProcessWindowMessage(HWND windowHandle, UINT message, WPARAM wParam, LPARAM lParam);

	static InputSystem* GetCurrent() { return instance; }
	static DeviceType GetActiveDevice() { return currentDeviceType; }
	const IPointerInput* GetPointerInput() const { return pointerInput; }
	IInputDevice* GetDevice(DeviceType deviceType) const 
	{
		auto it = device.find(deviceType);
		return (it != device.end()) ? it->second.get() : nullptr;
	}
};

