#pragma once
#include <unordered_map>
#include "IInputDevice.h"
#include <memory>

enum DeviceType
{
	GAME_PAD,
	KEYBOARD,

};
class InputSystem
{
private:
	static DeviceType currentDeviceType;// = GAME_PAD;
	std::unordered_map<DeviceType, std::unique_ptr<IInputDevice>>device;
	void ChangeDevice(DeviceType newDeviceType);

public:

	void Init();
	void Update();
	void Uninit();

	static DeviceType GetActiveDevice() { return currentDeviceType; }
	IInputDevice* GetDevice(DeviceType deviceType) const 
	{
		auto it = device.find(deviceType);
		return (it != device.end()) ? it->second.get() : nullptr;
	}
};

