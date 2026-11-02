#include "InputSystem.h"
#include "GamePadDevice.h"
#include "KeyboardMouseDevice.h"
#include "InputAction.h"
#include <iostream>
 DeviceType InputSystem::sCurrentDeviceType = DeviceType::GamePad;
 InputSystem* InputSystem::sInstance = nullptr;

void InputSystem::Init()
{
	sInstance = this;

	//ストラテジパターンを登録
	mDevice[DeviceType::GamePad] = std::make_unique<GamePadDevice>();
	auto keyboardMouseDevice = std::make_unique<KeyboardMouseDevice>();
	mPointerInput = keyboardMouseDevice.get();
	mDevice[DeviceType::KeyboardMouse] = std::move(keyboardMouseDevice);

	mDevice[sCurrentDeviceType]->EnterDevice();
	InputAction::Init(this);
}


void InputSystem::Update()
{
	for (auto& [type, dev] : mDevice)
	{
		dev->Update();	//それぞれのデバイスの入力状態を更新
	}

	for (auto& [type, Idev] : mDevice)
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
	//操作対象ではないウィンドウへ届いた入力はゲーム操作に使用しない
	if (windowHandle != ::GetForegroundWindow())
	{
		return;
	}

	//キーボード・マウスを管理するデバイスへWin32メッセージを転送する
	auto deviceIterator = mDevice.find(DeviceType::KeyboardMouse);
	if (deviceIterator == mDevice.end())
	{
		return;
	}

	KeyboardMouseDevice* keyboardMouseDevice =
		dynamic_cast<KeyboardMouseDevice*>(deviceIterator->second.get());
	if (keyboardMouseDevice)
	{
		keyboardMouseDevice->HandleWindowMessage(message, wParam, lParam);
	}
}

void InputSystem::ChangeDevice(DeviceType newDeviceType)
{

	if (newDeviceType == sCurrentDeviceType)return;

	mDevice[sCurrentDeviceType]->ExitDevice();
	sCurrentDeviceType = newDeviceType;

	mDevice[sCurrentDeviceType]->EnterDevice();
	std::cout << static_cast<int>(sCurrentDeviceType) << std::endl;

}

void InputSystem::Uninit()
{
	mDevice[sCurrentDeviceType]->ExitDevice();
	mPointerInput = nullptr;
	mDevice.clear();
	if (sInstance == this)
	{
		sInstance = nullptr;
	}
}
