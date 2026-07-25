#include "InputSystem.h"
#include "KeyboardDevice.h"
#include "GamePadDevice.h"
#include "InputAction.h"
#include <iostream>
 DeviceType InputSystem::currentDeviceType = GAME_PAD;

void InputSystem::Init()
{
	//ストラテジパターンを登録
	device[KEYBOARD] = std::make_unique<KeyboardDevice>();
	device[GAME_PAD] = std::make_unique<GamePadDevice>();

	device[currentDeviceType]->EnterDevice();
	InputAction::Init(this);
}

void InputSystem::Update()
{
	

	for (auto& [type, dev] : device)
	{
		dev->Update();	//それぞれのデバイスの入力状態を更新
	}

	for (auto& [type, Idev] : device)
	{
		//入力があったデバイスを７アクティブデバイスに
		if (Idev->HasAnyInput())
		{
			ChangeDevice(type);
			break;
		}
	}


}

void InputSystem::ChangeDevice(DeviceType newDeviceType)
{

	if (newDeviceType == currentDeviceType)return;


	
	device[currentDeviceType]->ExitDevice();
	currentDeviceType = newDeviceType;

	device[currentDeviceType]->EnterDevice();
	std::cout << currentDeviceType << std::endl;

}

void InputSystem::Uninit()
{
	device[currentDeviceType]->ExitDevice();
	device.clear();
	///for()
}
