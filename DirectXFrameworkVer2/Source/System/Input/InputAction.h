#pragma once
#include "InputSystem.h"
#include "Mapping.h"
#include <variant>

class InputAction
{
private:

	struct Binding
	{
		ActionMap actionMap;
		ActionType actionType;
		BindingType bindingType;
		BindingValue bindingValue;
		DeviceType deviceType;
	};
	static InputSystem* sInputSystem;
	static std::unordered_map<Action, std::vector<Binding>> sBindings;
	static ActionMap sCurrentActionMap;
	static bool sIsEnabled;
public:
	static void Init(InputSystem* system);

	static void Bind(Action action, const Binding& binding);

	static bool Pressed(Action action);
	static bool Triggered(Action action);
	static bool Released(Action action);

	static float GetAxis(Action action);
	static DirectX::XMFLOAT2 GetVector2(Action action);

	static void ChangeActionMap(ActionMap actionMap);
	static ActionMap GetCurrentActionMap() { return sCurrentActionMap; }
	static void SetEnabled(bool enabled) { sIsEnabled = enabled; }
	static bool IsEnabled() { return sIsEnabled; }


};

