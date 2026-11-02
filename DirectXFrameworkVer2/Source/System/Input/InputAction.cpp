#include "InputAction.h"
#include "InputSystem.h"
#include <cmath>
#include <iostream>
#include <SimpleMath.h>

 std::unordered_map<Action, std::vector<InputAction::Binding>> InputAction::sBindings;
 InputSystem*  InputAction::sInputSystem = nullptr;
 ActionMap InputAction::sCurrentActionMap = ActionMap::Player;
 bool InputAction::sIsEnabled = true;

void InputAction::Init(InputSystem* system)
{
	sInputSystem = system;
	sBindings.clear();


	//Binding keyjump;
	//keyjump.actionMap = ActionMap::Player;
	//keyjump.actionType = ActionType::Button;
	//keyjump.bindingValue = ButtonBinding{ VK_SPACE };
	//keyjump.deviceType = DeviceType::KeyboardMouse;
	//Bind(JUMP, keyjump);


	//Binding contjump;
	//contjump.actionMap = ActionMap::Player;
	//contjump.actionType = ActionType::Button;
	//contjump.bindingValue = ButtonBinding{ XINPUT_A };
	//contjump.deviceType = DeviceType::GamePad;
	//Bind(JUMP, contjump);



	/*Binding conMove;
	conMove.actionMap = ActionMap::Player;
	conMove.actionType = ActionType::Vector2;
	conMove.bindingValue = Vector2Binding{ GamePadAnalogCode::LeftStickY,GamePadAnalogCode::RightTrigger,GamePadAnalogCode::LeftTrigger ,GamePadAnalogCode::LeftStickX };
	conMove.deviceType = DeviceType::GamePad;
	Bind(Action::Move, conMove);*/
	
	
	//歩き
	{
		//キー移動
		Binding keyMove;
		keyMove.actionMap = ActionMap::Player;
		keyMove.actionType = ActionType::Vector2;
		keyMove.bindingValue = Vector2Binding{ KeyCode::W ,KeyCode::S,KeyCode::A,KeyCode::D};
		keyMove.deviceType = DeviceType::KeyboardMouse;
		Bind(Action::Move, keyMove);

		////ゲームパッド移動
		Binding conMove;
		conMove.actionMap = ActionMap::Player;
		conMove.actionType = ActionType::Vector2;
		conMove.bindingValue = Vector2Binding{ GamePadAnalogCode::LeftStickY,GamePadAnalogCode::LeftStickY,GamePadAnalogCode::LeftStickX ,GamePadAnalogCode::LeftStickX };

		//conMove.bindingValue = Vector2Binding{ GamePadAnalogCode::LeftStickX , GamePadAnalogCode::LeftStickX, GamePadAnalogCode::LeftStickY , GamePadAnalogCode::LeftStickY };
		conMove.deviceType = DeviceType::GamePad;
		Bind(Action::Move, conMove);
	}

	//ダッシュ
	{
		//キー移動
		Binding keyDash;
		keyDash.actionMap = ActionMap::Player;
		keyDash.actionType = ActionType::Button;
		keyDash.bindingValue = ButtonBinding{ KeyCode::ShiftKey };
		keyDash.deviceType = DeviceType::KeyboardMouse;
		Bind(Action::Dash, keyDash);

		////ゲームパッドダッシュ
		Binding conDash;
		conDash.actionMap = ActionMap::Player;
		conDash.actionType = ActionType::Button;
		conDash.bindingValue = ButtonBinding{ GamePadButton::LeftShoulder };
		conDash.deviceType = DeviceType::GamePad;
		Bind(Action::Dash, conDash);
	}


	// 一人称カメラの視点操作
	{
		Binding keyLook;
		keyLook.actionMap = ActionMap::Player;
		keyLook.actionType = ActionType::Vector2;
		keyLook.bindingValue = Vector2Binding
		{
			KeyCode::UpKey,
			KeyCode::DownKey,
			KeyCode::LeftKey,
			KeyCode::RightKey
		};
		keyLook.deviceType = DeviceType::KeyboardMouse;
		Bind(Action::Look, keyLook);

		//マウスのフレーム間移動量を一人称カメラの視点操作へ割り当てる
		Binding mouseLook;
		mouseLook.actionMap = ActionMap::Player;
		mouseLook.actionType = ActionType::Vector2;
		mouseLook.bindingValue = Vector2Binding
		{
			MouseAxis::MoveY,
			MouseAxis::MoveY,
			MouseAxis::MoveX,
			MouseAxis::MoveX
		};
		mouseLook.deviceType = DeviceType::KeyboardMouse;
		Bind(Action::MouseLook, mouseLook);

		Binding conLook;
		conLook.actionMap = ActionMap::Player;
		conLook.actionType = ActionType::Vector2;
		conLook.bindingValue = Vector2Binding
		{
			GamePadAnalogCode::RightStickY,
			GamePadAnalogCode::RightStickY,
			GamePadAnalogCode::RightStickX,
			GamePadAnalogCode::RightStickX
		};
		conLook.deviceType = DeviceType::GamePad;
		Bind(Action::Look, conLook);
	}
	
	//しゃがみ
	{
		//キーしゃがみ
		Binding keySquat;
		keySquat.actionMap = ActionMap::Player;
		keySquat.actionType = ActionType::Button;
		keySquat.bindingValue = ButtonBinding{ KeyCode::C};
		keySquat.deviceType = DeviceType::KeyboardMouse;
		Bind(Action::Squat, keySquat);

		//パッドしゃがみ
		Binding conSquat;
		conSquat.actionMap = ActionMap::Player;
		conSquat.actionType = ActionType::Button;
		conSquat.bindingValue = ButtonBinding{ GamePadButton::B };
		conSquat.deviceType = DeviceType::GamePad;
		Bind(Action::Squat, conSquat);
	}

	//インタラクト
	// 取得プロンプトのキー画像はこの割り当てを案内するため、変更時は画像も合わせる。
	{
		//キーインタラクト
		Binding keyInteract;
		keyInteract.actionMap = ActionMap::Player;
		keyInteract.actionType = ActionType::Button;
		keyInteract.bindingValue = ButtonBinding{ KeyCode::F };
		keyInteract.deviceType = DeviceType::KeyboardMouse;
		Bind(Action::Interact, keyInteract);

		//パッドインタラクト
		Binding padInteract;
		padInteract.actionMap = ActionMap::Player;
		padInteract.actionType = ActionType::Button;
		padInteract.bindingValue = ButtonBinding{ GamePadButton::A };
		padInteract.deviceType = DeviceType::GamePad;
		Bind(Action::Interact, padInteract);
	}

	//選択中アイテムの使用
	{
		Binding mouseUseItem;
		mouseUseItem.actionMap = ActionMap::Player;
		mouseUseItem.actionType = ActionType::Button;
		mouseUseItem.bindingValue = ButtonBinding{ MouseButton::Left };
		mouseUseItem.deviceType = DeviceType::KeyboardMouse;
		Bind(Action::UseItem, mouseUseItem);

		Binding padUseItem;
		padUseItem.actionMap = ActionMap::Player;
		padUseItem.actionType = ActionType::Button;
		padUseItem.bindingValue = ButtonBinding{ GamePadButton::RightShoulder };
		padUseItem.deviceType = DeviceType::GamePad;
		Bind(Action::UseItem, padUseItem);
	}

	//マウスホイールとゲームパッド左右で所持スロットを切り替える
	{
		Binding mouseSelectItem;
		mouseSelectItem.actionMap = ActionMap::Player;
		mouseSelectItem.actionType = ActionType::Axis;
		mouseSelectItem.bindingValue = AxisBinding{ MouseAxis::Wheel, MouseAxis::Wheel };
		mouseSelectItem.deviceType = DeviceType::KeyboardMouse;
		Bind(Action::SelectItemSlot, mouseSelectItem);

		Binding padSelectItem;
		padSelectItem.actionMap = ActionMap::Player;
		padSelectItem.actionType = ActionType::Axis;
		padSelectItem.bindingValue = AxisBinding{ GamePadButton::LeftButton, GamePadButton::RightButton };
		padSelectItem.deviceType = DeviceType::GamePad;
		Bind(Action::SelectItemSlot, padSelectItem);
	}
	

	//UIのマウスクリック
	{
		Binding playerMouseClick;
		playerMouseClick.actionMap = ActionMap::Player;
		playerMouseClick.actionType = ActionType::Button;
		playerMouseClick.bindingValue = ButtonBinding{ MouseButton::Left };
		playerMouseClick.deviceType = DeviceType::KeyboardMouse;
		Bind(Action::UIClick, playerMouseClick);

		Binding uiMouseClick = playerMouseClick;
		uiMouseClick.actionMap = ActionMap::UI;
		Bind(Action::UIClick, uiMouseClick);
	}

	//UIのキーボード・ゲームパッド決定
	{
		Binding keySubmit;
		keySubmit.actionMap = ActionMap::UI;
		keySubmit.actionType = ActionType::Button;
		keySubmit.bindingValue = ButtonBinding{ KeyCode::EnterKey };
		keySubmit.deviceType = DeviceType::KeyboardMouse;
		Bind(Action::Decide, keySubmit);

		Binding padSubmit;
		padSubmit.actionMap = ActionMap::UI;
		padSubmit.actionType = ActionType::Button;
		padSubmit.bindingValue = ButtonBinding{ GamePadButton::A };
		padSubmit.deviceType = DeviceType::GamePad;
		Bind(Action::Decide, padSubmit);
	}

	//UIの上下選択
	{
		Binding keyVerticalSelection;
		keyVerticalSelection.actionMap = ActionMap::UI;
		keyVerticalSelection.actionType = ActionType::Axis;
		keyVerticalSelection.bindingValue = AxisBinding
		{
			KeyCode::UpKey,
			KeyCode::DownKey
		};
		keyVerticalSelection.deviceType = DeviceType::KeyboardMouse;
		Bind(Action::SelectVertical, keyVerticalSelection);

		Binding padVerticalSelection;
		padVerticalSelection.actionMap = ActionMap::UI;
		padVerticalSelection.actionType = ActionType::Axis;
		padVerticalSelection.bindingValue = AxisBinding
		{
			GamePadButton::Up,
			GamePadButton::Down
		};
		padVerticalSelection.deviceType = DeviceType::GamePad;
		Bind(Action::SelectVertical, padVerticalSelection);

		//左アナログスティックでもUIの上下選択を行えるようにする
		Binding padAnalogVerticalSelection;
		padAnalogVerticalSelection.actionMap = ActionMap::UI;
		padAnalogVerticalSelection.actionType = ActionType::Axis;
		padAnalogVerticalSelection.bindingValue = AxisBinding
		{
			GamePadAnalogCode::LeftStickY,
			GamePadAnalogCode::LeftStickY
		};
		padAnalogVerticalSelection.deviceType = DeviceType::GamePad;
		Bind(Action::SelectVertical, padAnalogVerticalSelection);
	}


}
void InputAction::Bind(Action action, const Binding& binding)
{
	sBindings[action].push_back(binding);
}

bool InputAction::Pressed(Action action)
{
	if (!sIsEnabled)return false;
	auto it = sBindings.find(action);
	if (it == sBindings.end())return false;

	for (const Binding& b : it->second)
	{
		IInputDevice* device = sInputSystem->GetDevice(b.deviceType);

		if (!device) continue;
		if (b.actionMap != sCurrentActionMap)continue;
		if (b.deviceType != sInputSystem->GetActiveDevice()) continue;
		if (b.actionType != ActionType::Button) continue;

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
	if (!sIsEnabled)return false;
	auto it = sBindings.find(action);
	if (it == sBindings.end())return false;

	for (const Binding& b : it->second)
	{
		IInputDevice* device = sInputSystem->GetDevice(b.deviceType);

		if (!device) continue;
		if (b.actionMap != sCurrentActionMap)continue;
		if (b.deviceType != sInputSystem->GetActiveDevice()) continue;
		if (b.actionType != ActionType::Button) continue;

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
	if (!sIsEnabled)return false;
	auto it = sBindings.find(action);
	if (it == sBindings.end())return false;

	for (const Binding& b : it->second)
	{
		IInputDevice* device = sInputSystem->GetDevice(b.deviceType);

		if (!device) continue;
		if (b.actionMap != sCurrentActionMap)continue;
		if (b.deviceType != sInputSystem->GetActiveDevice()) continue;
		if (b.actionType != ActionType::Button) continue;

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
	if (!sIsEnabled)return 0.0f;
	auto it = sBindings.find(action);
	if (it == sBindings.end())return 0.0f;

	float axisValue = 0.0f;

	for (const Binding& b : it->second)
	{
		IInputDevice* device = sInputSystem->GetDevice(b.deviceType);

		if (!device) continue;
		if (b.actionMap != sCurrentActionMap)continue;
		if (b.deviceType != sInputSystem->GetActiveDevice()) continue;
		if (b.actionType != ActionType::Axis) continue;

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
	if (!sIsEnabled)return out;
	auto it = sBindings.find(action);
	if (it == sBindings.end())return out;

	for (const Binding& b : it->second)
	{
		IInputDevice* device = sInputSystem->GetDevice(b.deviceType);

		if (!device) continue;
		if (b.actionMap != sCurrentActionMap)continue;
		if (b.deviceType != sInputSystem->GetActiveDevice()) continue;
		if (b.actionType != ActionType::Vector2) continue;

		if (auto button = std::get_if<Vector2Binding>(&b.bindingValue))
		{
			return device->GetVector2(button->up, button->down, button->left, button->right);

		}
		return out;
	}

	return out;
}

void InputAction::ChangeActionMap(ActionMap actionMap)
{
	sCurrentActionMap = actionMap;
}

