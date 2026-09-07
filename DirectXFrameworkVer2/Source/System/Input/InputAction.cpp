#include "InputAction.h"
#include "InputSystem.h"
#include <cmath>
#include <iostream>
#include <SimpleMath.h>

 std::unordered_map<Action, std::vector<InputAction::Binding>> InputAction::m_bindings;
 InputSystem*  InputAction::inputSystem = nullptr;
 ActionMap InputAction::currentActionMap = PLAYER;
 bool InputAction::isEnabled = true;

void InputAction::Init(InputSystem* system)
{
	inputSystem = system;
	m_bindings.clear();


	//Binding keyjump;
	//keyjump.actionMap = PLAYER;
	//keyjump.actionType = BUTTON;
	//keyjump.bindingValue = ButtonBinding{ VK_SPACE };
	//keyjump.deviceType = KEYBOARD_MOUSE;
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
	
	
	//歩き
	{
		//キー移動
		Binding keyMove;
		keyMove.actionMap = PLAYER;
		keyMove.actionType = VECTOR2;
		keyMove.bindingValue = Vector2Binding{ KeyCode::W ,KeyCode::S,KeyCode::A,KeyCode::D};
		keyMove.deviceType = KEYBOARD_MOUSE;
		Bind(MOVE, keyMove);

		////ゲームパッド移動
		Binding conMove;
		conMove.actionMap = PLAYER;
		conMove.actionType = VECTOR2;
		conMove.bindingValue = Vector2Binding{ GamePadAnalogCode::XINPUT_LEFT_STICK_Y,GamePadAnalogCode::XINPUT_LEFT_STICK_Y,GamePadAnalogCode::XINPUT_LEFT_STICK_X ,GamePadAnalogCode::XINPUT_LEFT_STICK_X };

		//conMove.bindingValue = Vector2Binding{ GamePadAnalogCode::XINPUT_LEFT_STICK_X , GamePadAnalogCode::XINPUT_LEFT_STICK_X, GamePadAnalogCode::XINPUT_LEFT_STICK_Y , GamePadAnalogCode::XINPUT_LEFT_STICK_Y };
		conMove.deviceType = GAME_PAD;
		Bind(MOVE, conMove);
	}

	//ダッシュ
	{
		//キー移動
		Binding keyDash;
		keyDash.actionMap = PLAYER;
		keyDash.actionType = BUTTON;
		keyDash.bindingValue = ButtonBinding{ KeyCode::SHIFT_KEY };
		keyDash.deviceType = KEYBOARD_MOUSE;
		Bind(DASH, keyDash);

		////ゲームパッドダッシュ
		Binding conDash;
		conDash.actionMap = PLAYER;
		conDash.actionType = BUTTON;
		conDash.bindingValue = ButtonBinding{ GamePadButton::LEFT_SHOULDER };
		conDash.deviceType = GAME_PAD;
		Bind(DASH, conDash);
	}


	// 一人称カメラの視点操作
	{
		Binding keyLook;
		keyLook.actionMap = PLAYER;
		keyLook.actionType = VECTOR2;
		keyLook.bindingValue = Vector2Binding
		{
			KeyCode::UP_KEY,
			KeyCode::DOWN_KEY,
			KeyCode::LEFT_KEY,
			KeyCode::RIGHT_KEY
		};
		keyLook.deviceType = KEYBOARD_MOUSE;
		Bind(LOOK, keyLook);

		//マウスのフレーム間移動量を一人称カメラの視点操作へ割り当てる
		Binding mouseLook;
		mouseLook.actionMap = PLAYER;
		mouseLook.actionType = VECTOR2;
		mouseLook.bindingValue = Vector2Binding
		{
			MouseAxis::MoveY,
			MouseAxis::MoveY,
			MouseAxis::MoveX,
			MouseAxis::MoveX
		};
		mouseLook.deviceType = KEYBOARD_MOUSE;
		Bind(MOUSE_LOOK, mouseLook);

		Binding conLook;
		conLook.actionMap = PLAYER;
		conLook.actionType = VECTOR2;
		conLook.bindingValue = Vector2Binding
		{
			GamePadAnalogCode::XINPUT_RIGHT_STICK_Y,
			GamePadAnalogCode::XINPUT_RIGHT_STICK_Y,
			GamePadAnalogCode::XINPUT_RIGHT_STICK_X,
			GamePadAnalogCode::XINPUT_RIGHT_STICK_X
		};
		conLook.deviceType = GAME_PAD;
		Bind(LOOK, conLook);
	}
	
	//しゃがみ
	{
		//キーしゃがみ
		Binding keySquat;
		keySquat.actionMap = PLAYER;
		keySquat.actionType = BUTTON;
		keySquat.bindingValue = ButtonBinding{ KeyCode::C};
		keySquat.deviceType = KEYBOARD_MOUSE;
		Bind(SQUAT, keySquat);

		//パッドしゃがみ
		Binding conSquat;
		conSquat.actionMap = PLAYER;
		conSquat.actionType = BUTTON;
		conSquat.bindingValue = ButtonBinding{ GamePadButton::A };
		conSquat.deviceType = GAME_PAD;
		Bind(SQUAT, conSquat);
	}

	//インタラクト
	{
		//キーインタラクト
		Binding keyInteract;
		keyInteract.actionMap = PLAYER;
		keyInteract.actionType = BUTTON;
		keyInteract.bindingValue = ButtonBinding{ KeyCode::SPACE_KEY };
		keyInteract.deviceType = KEYBOARD_MOUSE;
		Bind(INTERACT, keyInteract);

		//パッドインタラクト
		Binding padInteract;
		padInteract.actionMap = PLAYER;
		padInteract.actionType = BUTTON;
		padInteract.bindingValue = ButtonBinding{ GamePadButton::X };
		padInteract.deviceType = GAME_PAD;
		Bind(INTERACT, padInteract);
	}

	//選択中アイテムの使用
	{
		Binding mouseUseItem;
		mouseUseItem.actionMap = PLAYER;
		mouseUseItem.actionType = BUTTON;
		mouseUseItem.bindingValue = ButtonBinding{ MouseButton::LEFT };
		mouseUseItem.deviceType = KEYBOARD_MOUSE;
		Bind(USE_ITEM, mouseUseItem);

		Binding padUseItem;
		padUseItem.actionMap = PLAYER;
		padUseItem.actionType = BUTTON;
		padUseItem.bindingValue = ButtonBinding{ GamePadButton::RIGHT_SHOULDER };
		padUseItem.deviceType = GAME_PAD;
		Bind(USE_ITEM, padUseItem);
	}

	//選択中アイテムを足元へ置く
	{
		Binding keyDropItem;
		keyDropItem.actionMap = PLAYER;
		keyDropItem.actionType = BUTTON;
		keyDropItem.bindingValue = ButtonBinding{ KeyCode::G };
		keyDropItem.deviceType = KEYBOARD_MOUSE;
		Bind(DROP_ITEM, keyDropItem);

		Binding padDropItem;
		padDropItem.actionMap = PLAYER;
		padDropItem.actionType = BUTTON;
		padDropItem.bindingValue = ButtonBinding{ GamePadButton::Y };
		padDropItem.deviceType = GAME_PAD;
		Bind(DROP_ITEM, padDropItem);
	}

	//マウスホイールとゲームパッド左右で所持スロットを切り替える
	{
		Binding mouseSelectItem;
		mouseSelectItem.actionMap = PLAYER;
		mouseSelectItem.actionType = AXIS;
		mouseSelectItem.bindingValue = AxisBinding{ MouseAxis::Wheel, MouseAxis::Wheel };
		mouseSelectItem.deviceType = KEYBOARD_MOUSE;
		Bind(SELECT_ITEM_SLOT, mouseSelectItem);

		Binding padSelectItem;
		padSelectItem.actionMap = PLAYER;
		padSelectItem.actionType = AXIS;
		padSelectItem.bindingValue = AxisBinding{ GamePadButton::LEFT_BUTTON, GamePadButton::RIGHT_BUTTON };
		padSelectItem.deviceType = GAME_PAD;
		Bind(SELECT_ITEM_SLOT, padSelectItem);
	}
	

	//UIのマウスクリック
	{
		Binding playerMouseClick;
		playerMouseClick.actionMap = PLAYER;
		playerMouseClick.actionType = BUTTON;
		playerMouseClick.bindingValue = ButtonBinding{ MouseButton::LEFT };
		playerMouseClick.deviceType = KEYBOARD_MOUSE;
		Bind(UI_CLICK, playerMouseClick);

		Binding uiMouseClick = playerMouseClick;
		uiMouseClick.actionMap = UI;
		Bind(UI_CLICK, uiMouseClick);
	}

	//UIのキーボード・ゲームパッド決定
	{
		Binding keySubmit;
		keySubmit.actionMap = UI;
		keySubmit.actionType = BUTTON;
		keySubmit.bindingValue = ButtonBinding{ KeyCode::ENTER_KEY };
		keySubmit.deviceType = KEYBOARD_MOUSE;
		Bind(DECIDE, keySubmit);

		Binding padSubmit;
		padSubmit.actionMap = UI;
		padSubmit.actionType = BUTTON;
		padSubmit.bindingValue = ButtonBinding{ GamePadButton::A };
		padSubmit.deviceType = GAME_PAD;
		Bind(DECIDE, padSubmit);
	}

	//UIの上下選択
	{
		Binding keyVerticalSelection;
		keyVerticalSelection.actionMap = UI;
		keyVerticalSelection.actionType = AXIS;
		keyVerticalSelection.bindingValue = AxisBinding
		{
			KeyCode::UP_KEY,
			KeyCode::DOWN_KEY
		};
		keyVerticalSelection.deviceType = KEYBOARD_MOUSE;
		Bind(SELECT_VERTICAL, keyVerticalSelection);

		Binding padVerticalSelection;
		padVerticalSelection.actionMap = UI;
		padVerticalSelection.actionType = AXIS;
		padVerticalSelection.bindingValue = AxisBinding
		{
			GamePadButton::UP,
			GamePadButton::DOWN
		};
		padVerticalSelection.deviceType = GAME_PAD;
		Bind(SELECT_VERTICAL, padVerticalSelection);

		//左アナログスティックでもUIの上下選択を行えるようにする
		Binding padAnalogVerticalSelection;
		padAnalogVerticalSelection.actionMap = UI;
		padAnalogVerticalSelection.actionType = AXIS;
		padAnalogVerticalSelection.bindingValue = AxisBinding
		{
			GamePadAnalogCode::XINPUT_LEFT_STICK_Y,
			GamePadAnalogCode::XINPUT_LEFT_STICK_Y
		};
		padAnalogVerticalSelection.deviceType = GAME_PAD;
		Bind(SELECT_VERTICAL, padAnalogVerticalSelection);
	}


}
void InputAction::Bind(Action action, const Binding& binding)
{
	m_bindings[action].push_back(binding);
}

bool InputAction::Pressed(Action action)
{
	if (!isEnabled)return false;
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
	if (!isEnabled)return false;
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
	if (!isEnabled)return false;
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
	if (!isEnabled)return 0.0f;
	auto it = m_bindings.find(action);
	if (it == m_bindings.end())return 0.0f;

	float axisValue = 0.0f;

	for (const Binding& b : it->second)
	{
		IInputDevice* device = inputSystem->GetDevice(b.deviceType);

		if (!device) continue;
		if (b.actionMap != currentActionMap)continue;
		if (b.deviceType != inputSystem->GetActiveDevice()) continue;
		if (b.actionType != AXIS) continue;

		if (auto button = std::get_if<AxisBinding>(&b.bindingValue))
		{
			const float bindingValue = device->GetAxis(button->negative, button->positive);

			//複数の軸入力では、入力値が最も強いものを採用
			if (std::fabs(bindingValue) > std::fabs(axisValue))
			{
				axisValue = bindingValue;
			}
		}

	}

	return axisValue;
}

DirectX::XMFLOAT2 InputAction::GetVector2(Action action)
{
	DirectX::XMFLOAT2 out = DirectX::XMFLOAT2(0, 0);
	if (!isEnabled)return out;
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

