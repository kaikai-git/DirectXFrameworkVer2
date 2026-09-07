#include "InputSystem.h"
#include "GamePadDevice.h"
#include "KeyboardMouseDevice.h"
#include "InputAction.h"
#include <iostream>
 DeviceType InputSystem::currentDeviceType = GAME_PAD;
 InputSystem* InputSystem::instance = nullptr;

void InputSystem::Init()
{
	instance = this;

	//ストラテジパターンを登録
	device[GAME_PAD] = std::make_unique<GamePadDevice>();
	auto keyboardMouseDevice = std::make_unique<KeyboardMouseDevice>();
	pointerInput = keyboardMouseDevice.get();
	device[KEYBOARD_MOUSE] = std::move(keyboardMouseDevice);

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

void InputSystem::ProcessWindowMessage(
	HWND windowHandle,
	UINT message,
	WPARAM wParam,
	LPARAM lParam)
{
	(void)lParam;

	//操作対象ではないウィンドウへ届いた入力はゲーム操作に使用しない
	if (windowHandle != ::GetForegroundWindow())
	{
		return;
	}

	//キーボード・マウスを管理するデバイスへWin32メッセージを転送する
	auto deviceIterator = device.find(KEYBOARD_MOUSE);
	if (deviceIterator == device.end())
	{
		return;
	}

	KeyboardMouseDevice* keyboardMouseDevice =
		dynamic_cast<KeyboardMouseDevice*>(deviceIterator->second.get());
	if (keyboardMouseDevice)
	{
		keyboardMouseDevice->HandleWindowMessage(message, wParam);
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
	pointerInput = nullptr;
	device.clear();
	if (instance == this)
	{
		instance = nullptr;
	}
}
