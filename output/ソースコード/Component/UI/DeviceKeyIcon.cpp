#include "DeviceKeyIcon.h"

#include "Image.h"

void DeviceKeyIcon::Apply(Image* target, const std::string& keyboardIconKey, const std::string& gamepadIconKey)
{
	if (!target)
	{
		return;
	}
	const DeviceType device = InputSystem::GetActiveDevice();
	const std::string& key = device == DeviceType::GamePad ? gamepadIconKey : keyboardIconKey;
	if (mAppliedTarget == target && mAppliedDevice == device && mAppliedIconKey == key)
	{
		return;
	}
	target->SetImage(key);
	mAppliedTarget = target;
	mAppliedDevice = device;
	mAppliedIconKey = key;
}

void DeviceKeyIcon::Reset()
{
	mAppliedTarget = nullptr;
	mAppliedIconKey.clear();
}
