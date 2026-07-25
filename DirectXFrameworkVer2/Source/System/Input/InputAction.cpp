#include "InputAction.h"
#include "InputSystem.h"
#include <iostream>
#include <SimpleMath.h>

 std::unordered_map<Action, std::vector<InputAction::Binding>> InputAction::m_bindings;
 InputSystem*  InputAction::inputSystem = nullptr;
 ActionMap InputAction::currentActionMap = PLAYER;

void InputAction::Init(InputSystem* system)
{
	inputSystem = system;


	//Binding keyjump;
	//keyjump.actionMap = PLAYER;
	//keyjump.actionType = BUTTON;
	//keyjump.bindingValue = ButtonBinding{ VK_SPACE };
	//keyjump.deviceType = KEYBOARD;
	//Bind(JUMP, keyjump);


	//Binding contjump;
	//contjump.actionMap = PLAYER;
	//contjump.actionType = BUTTON;
	//contjump.bindingValue = ButtonBinding{ XINPUT_A };
	//contjump.deviceType = GAME_PAD;
	//Bind(JUMP, contjump);



	/*Binding conMove;
	conMove.actionMap = PLAYER;
	conMove.actionType = VECTOR2;
	conMove.bindingValue = Vector2Binding{ GamePadAnalogCode::XINPUT_LEFT_STICK_Y,GamePadAnalogCode::XINPUT_RIGHT_TRIGGER,GamePadAnalogCode::XINPUT_LEFT_TRIGGER ,GamePadAnalogCode::XINPUT_LEFT_STICK_X };
	conMove.deviceType = GAME_PAD;
	Bind(MOVE, conMove);*/
	
	
	//移動
	{
		//キー移動
		Binding keyMove;
		keyMove.actionMap = PLAYER;
		keyMove.actionType = AXIS;
		keyMove.bindingValue = AxisBinding{ KeyCode::A ,KeyCode::D };
		keyMove.deviceType = KEYBOARD;
		Bind(MOVE, keyMove);

		//ゲームパッド移動
		Binding conMove;
		conMove.actionMap = PLAYER;
		conMove.actionType = AXIS;
		conMove.bindingValue = AxisBinding{ GamePadAnalogCode::XINPUT_LEFT_STICK_X , GamePadAnalogCode::XINPUT_LEFT_STICK_X };
		conMove.deviceType = GAME_PAD;
		Bind(MOVE, conMove);
	}
	


	//ジャンプ
	{
		//キージャンプ
		Binding keyJump;
		keyJump.actionMap = PLAYER;
		keyJump.actionType = BUTTON;
		keyJump.bindingValue = ButtonBinding{ KeyCode::SPACE_KEY };
		keyJump.deviceType = KEYBOARD;
		Bind(JUMP, keyJump);


		//パッドジャンプ
		Binding conump;
		conump.actionMap = PLAYER;
		conump.actionType = BUTTON;
		conump.bindingValue = ButtonBinding{ GamePadButton::A };
		conump.deviceType = GAME_PAD;
		Bind(JUMP, conump);


	}
	

	//犬伸縮
	{
		//キー犬伸びる
		Binding keyDogStretch;
		keyDogStretch.actionMap = PLAYER;
		keyDogStretch.actionType = AXIS;
		keyDogStretch.bindingValue = AxisBinding{ KeyCode::LEFT_KEY , KeyCode::RIGHT_KEY };
		keyDogStretch.deviceType = KEYBOARD;
		Bind(DOG_STRETCH, keyDogStretch);

		//パッド犬伸びる
		Binding ConDogStretch;
		ConDogStretch.actionMap = PLAYER;
		ConDogStretch.actionType = AXIS;
		ConDogStretch.bindingValue = AxisBinding{ GamePadAnalogCode::XINPUT_RIGHT_STICK_X , GamePadAnalogCode::XINPUT_RIGHT_STICK_X };
		ConDogStretch.deviceType = GAME_PAD;
		Bind(DOG_STRETCH, ConDogStretch);

	}

	//猫伸縮
	{
		//キー猫伸びる
		Binding ConCatStretch;
		ConCatStretch.actionMap = PLAYER;
		ConCatStretch.actionType = AXIS;
		ConCatStretch.bindingValue = AxisBinding{ KeyCode::DOWN_KEY,KeyCode::UP_KEY };
		ConCatStretch.deviceType = KEYBOARD;
		Bind(CAT_STRECTH, ConCatStretch);

		//パッド猫伸びる
		Binding keyCatStretch;
		keyCatStretch.actionMap = PLAYER;
		keyCatStretch.actionType = AXIS;
		keyCatStretch.bindingValue = AxisBinding{ GamePadAnalogCode::XINPUT_RIGHT_STICK_Y,GamePadAnalogCode::XINPUT_RIGHT_STICK_Y };
		keyCatStretch.deviceType = GAME_PAD;
		Bind(CAT_STRECTH, keyCatStretch);

	}
	

	//キャラ切り替え
	{
		//キーキャラ切り替え
		Binding keySwtich;
		keySwtich.actionMap = PLAYER;
		keySwtich.actionType = BUTTON;
		keySwtich.bindingValue = ButtonBinding{ KeyCode::C };
		keySwtich.deviceType = KEYBOARD;
		Bind(SWITCH_CHARA, keySwtich);

		//パッドキャラ切り替え
		Binding conSwitch;
		conSwitch.actionMap = PLAYER;
		conSwitch.actionType = BUTTON;
		conSwitch.bindingValue = ButtonBinding{ GamePadButton::LEFT_SHOULDER };
		conSwitch.deviceType = GAME_PAD;
		Bind(SWITCH_CHARA, conSwitch);

	}
	

	//つかみ
	{
		//キーつかみ
		Binding keyGrip;
		keyGrip.actionMap = PLAYER;
		keyGrip.actionType = BUTTON;
		keyGrip.bindingValue = ButtonBinding{ KeyCode::F };
		keyGrip.deviceType = KEYBOARD;
		Bind(GRIP, keyGrip);

		//パッドつかみ
		Binding comGrip;
		comGrip.actionMap = PLAYER;
		comGrip.actionType = BUTTON;
		comGrip.bindingValue = ButtonBinding{ GamePadButton::RIGHT_SHOULDER };
		comGrip.deviceType = GAME_PAD;
		Bind(GRIP, comGrip);
	}
	
	//UIのバインド
	//決定
	{
		//キー決定
		Binding keyDecide;
		keyDecide.actionMap = PLAYER;
		keyDecide.actionType = BUTTON;
		keyDecide.bindingValue = ButtonBinding{ KeyCode::SPACE_KEY };
		keyDecide.deviceType = KEYBOARD;
		Bind(DECIDE, keyDecide);

		//パッド決定
		Binding comDecide;
		comDecide.actionMap = PLAYER;
		comDecide.actionType = BUTTON;
		comDecide.bindingValue = ButtonBinding{ GamePadButton::A };
		comDecide.deviceType = GAME_PAD;
		Bind(DECIDE, comDecide);
	}

	//もどる
	{
		//キーもどる
		Binding keyBack;
		keyBack.actionMap = PLAYER;
		keyBack.actionType = BUTTON;
		keyBack.bindingValue = ButtonBinding{ KeyCode::B };
		keyBack.deviceType = KEYBOARD;
		Bind(CANCEL, keyBack);

		//パッドもどる
		Binding conCancel;
		conCancel.actionMap = PLAYER;
		conCancel.actionType = BUTTON;
		conCancel.bindingValue = ButtonBinding{ GamePadButton::B };
		conCancel.deviceType = GAME_PAD;
		Bind(CANCEL, conCancel);
	}

	//UI選択横
	{
		//キー横
		Binding keyHorizontal;
		keyHorizontal.actionMap = PLAYER;
		keyHorizontal.actionType = AXIS;
		keyHorizontal.bindingValue = AxisBinding{ KeyCode::A, KeyCode::D};
		keyHorizontal.deviceType = KEYBOARD;
		Bind(SELECT_HORIZONTAL, keyHorizontal);

		//パッド横
		Binding conHorizontal;
		conHorizontal.actionMap = PLAYER;
		conHorizontal.actionType = AXIS;
		conHorizontal.bindingValue = AxisBinding{ GamePadAnalogCode::XINPUT_LEFT_STICK_X,  GamePadAnalogCode::XINPUT_LEFT_STICK_X};
		conHorizontal.deviceType = GAME_PAD;
		Bind(SELECT_HORIZONTAL, conHorizontal);
	}

	//UI選択tate
	{
		//キー縦
		Binding keyVertical;
		keyVertical.actionMap = PLAYER;
		keyVertical.actionType = AXIS;
		keyVertical.bindingValue = AxisBinding{ KeyCode::S, KeyCode::W};
		keyVertical.deviceType = KEYBOARD;
		Bind(SELECT_VERTICAL, keyVertical);

		//パッド縦
		Binding conVertical;
		conVertical.actionMap = PLAYER;
		conVertical.actionType = AXIS;
		conVertical.bindingValue = AxisBinding{ GamePadAnalogCode::XINPUT_LEFT_STICK_Y,  GamePadAnalogCode::XINPUT_LEFT_STICK_Y };
		conVertical.deviceType = GAME_PAD;
		Bind(SELECT_VERTICAL, conVertical);
	}

	//オプション
	{
		//キーオプション
		Binding keySwitchOption;
		keySwitchOption.actionMap = PLAYER;
		keySwitchOption.actionType = BUTTON;
		keySwitchOption.bindingValue = ButtonBinding{ KeyCode::ESCAPE_KEY };
		keySwitchOption.deviceType = KEYBOARD;

		Bind(SWITCH_OPTION, keySwitchOption);

		//パッドオプション
		Binding conSwitchOption;
		conSwitchOption.actionMap = PLAYER;
		conSwitchOption.actionType = BUTTON;
		conSwitchOption.bindingValue = ButtonBinding{ GamePadButton::START};
		conSwitchOption.deviceType = GAME_PAD;
		Bind(SWITCH_OPTION, conSwitchOption);
	}

	//Binding conMove;
	//conMove.actionMap = PLAYER;
	//conMove.actionType = VALUE;
	//conMove.bindingValue = AxisBinding{ XINPUT_B,XINPUT_LEFT_STICK_X };
	//conMove.deviceType = GAME_PAD;
	//Bind(MOVE, conMove);

	/*Binding conMove;
	conMove.actionMap = PLAYER;
	conMove.actionType = VALUE;
	keyjump.bindingValue = AxisBinding{ XINPUT_LEFT_SHOULDER,XINPUT_LEFT_SHOULDER,XINPUT_LEFT_SHOULDER,XINPUT_LEFT_SHOULDER };
	conMove.deviceType = GAME_PAD;
	Bind(MOVE, conMove);*/


}
void InputAction::Bind(Action action, const Binding& binding)
{
	m_bindings[action].push_back(binding);
}

bool InputAction::Pressed(Action action)
{
	auto it = m_bindings.find(action);
	if (it == m_bindings.end())return false;

	for (const Binding& b : it->second)
	{
		IInputDevice* device = inputSystem->GetDevice(b.deviceType);

		if (!device) continue;
		if (b.actionMap != currentActionMap)continue;
		if (b.deviceType != inputSystem->GetActiveDevice()) continue;
		if (b.actionType != BUTTON) continue;

		if (auto button = std::get_if<ButtonBinding>(&b.bindingValue))
		if (device->IsPressed(button->key))
		{
			return true;
		}
	}

	return false;
}

bool InputAction::Triggered(Action action)
{
	auto it = m_bindings.find(action);
	if (it == m_bindings.end())return false;

	for (const Binding& b : it->second)
	{
		IInputDevice* device = inputSystem->GetDevice(b.deviceType);

		if (!device) continue;
		if (b.actionMap != currentActionMap)continue;
		if (b.deviceType != inputSystem->GetActiveDevice()) continue;
		if (b.actionType != BUTTON) continue;

		if(auto button = std::get_if<ButtonBinding>(&b.bindingValue))
		if (device->IsTriggered(button->key))
		{
			return true;
		}
	}

	return false;
}

bool InputAction::Released(Action action)
{
	auto it = m_bindings.find(action);
	if (it == m_bindings.end())return false;

	for (const Binding& b : it->second)
	{
		IInputDevice* device = inputSystem->GetDevice(b.deviceType);

		if (!device) continue;
		if (b.actionMap != currentActionMap)continue;
		if (b.deviceType != inputSystem->GetActiveDevice()) continue;
		if (b.actionType != BUTTON) continue;

		if (auto button = std::get_if<ButtonBinding>(&b.bindingValue))
		if (device->IsReleased(button->key))
		{
			return true;
		}
	}

	return false;
}

float InputAction::GetAxis(Action action)
{
	auto it = m_bindings.find(action);
	if (it == m_bindings.end())return false;

	for (const Binding& b : it->second)
	{
		IInputDevice* device = inputSystem->GetDevice(b.deviceType);

		if (!device) continue;
		if (b.actionMap != currentActionMap)continue;
		if (b.deviceType != inputSystem->GetActiveDevice()) continue;
		if (b.actionType != AXIS) continue;

		if (auto button = std::get_if<AxisBinding>(&b.bindingValue))
		{
			return device->GetAxis(button->negative, button->positive);

		}

	}

	return 0.0f;
}

DirectX::XMFLOAT2 InputAction::GetVector2(Action action)
{
	DirectX::XMFLOAT2 out = DirectX::XMFLOAT2(0, 0);
	auto it = m_bindings.find(action);
	if (it == m_bindings.end())return out;

	for (const Binding& b : it->second)
	{
		IInputDevice* device = inputSystem->GetDevice(b.deviceType);

		if (!device) continue;
		if (b.actionMap != currentActionMap)continue;
		if (b.deviceType != inputSystem->GetActiveDevice()) continue;
		if (b.actionType != VECTOR2) continue;

		if (auto button = std::get_if<Vector2Binding>(&b.bindingValue))
		{
			return device->GetVector2(button->up, button->down, button->left, button->right);

		}
		return out;
	}

	return out;
}

void InputAction::ChangeActionMap(ActionMap _actionMap)
{
	currentActionMap = _actionMap;
}

