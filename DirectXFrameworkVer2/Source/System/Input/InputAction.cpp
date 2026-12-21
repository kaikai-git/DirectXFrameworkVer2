#include "InputAction.h"
#include "InputSystem.h"
#include <cmath>
#include <iostream>
#include <SimpleMath.h>

 std::unordered_map<Action, std::vector<InputAction::Binding>> InputAction::sBindings;
 InputSystem*  InputAction::sInputSystem = nullptr;
 ActionMap InputAction::sCurrentActionMap = ActionMap::Player;
 bool InputAction::sIsEnabled = true;

/**
 * @details
 * - 入力デバイスの参照を設定し、以前のバインドとアクションマップ切り替えの予約を破棄する。
 * - プレイヤー操作とUI操作の各アクションへ、アクションマップごとに入力をバインドする。
 */
void InputAction::Init(InputSystem* system)
{
	sInputSystem = system;
	sBindings.clear();
	sPendingActionMap.reset();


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

		//ゲームパッドダッシュ
		// 移動中のスティックから指を離さずに押せる左スティック押し込みで走り始め、
		// スティックを戻すまで走り続けられるよう、押し続ける必要のないStartDashへ割り当てる。
		Binding conDash;
		conDash.actionMap = ActionMap::Player;
		conDash.actionType = ActionType::Button;
		conDash.bindingValue = ButtonBinding{ GamePadButton::LeftThumb };
		conDash.deviceType = DeviceType::GamePad;
		Bind(Action::StartDash, conDash);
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
	// しゃがみ操作の操作ガイド（CrouchTutorialTrigger）のキー画像はこの割り当てを表示するため、変更時は画像も合わせる。
	{
		//キーしゃがみ
		Binding keySquat;
		keySquat.actionMap = ActionMap::Player;
		keySquat.actionType = ActionType::Button;
		keySquat.bindingValue = ButtonBinding{ KeyCode::C};
		keySquat.deviceType = DeviceType::KeyboardMouse;
		Bind(Action::Squat, keySquat);

		//パッドしゃがみ
		// 視点操作中の右スティックから指を離さずに押せるよう、右スティック押し込みへ割り当てる。
		Binding conSquat;
		conSquat.actionMap = ActionMap::Player;
		conSquat.actionType = ActionType::Button;
		conSquat.bindingValue = ButtonBinding{ GamePadButton::RightThumb };
		conSquat.deviceType = DeviceType::GamePad;
		Bind(Action::Squat, conSquat);
	}

	//インタラクト
	// 取得プロンプトと長押しの操作ガイド（HoldProgressPrompt）のキー画像はこの割り当てを表示するため、変更時は画像も合わせる。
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

		// RB/LBは左右のリーンに使うため、アイテム使用は空いているXボタンへ割り当てる。
		Binding padUseItem;
		padUseItem.actionMap = ActionMap::Player;
		padUseItem.actionType = ActionType::Button;
		padUseItem.bindingValue = ButtonBinding{ GamePadButton::X };
		padUseItem.deviceType = DeviceType::GamePad;
		Bind(Action::UseItem, padUseItem);
		// 構え中も右スティックから指を離さず投げられるよう、RTでも使用できるようにする。
		padUseItem.bindingValue = ButtonBinding{ GamePadAnalogCode::RightTrigger };
		Bind(Action::UseItem, padUseItem);
	}

	// 瓶の構えは押している間だけ有効にし、マウスとゲームパッドで同じアクションへ割り当てる。
	{
		Binding mouseAim;
		mouseAim.actionMap = ActionMap::Player;
		mouseAim.actionType = ActionType::Button;
		mouseAim.bindingValue = ButtonBinding{ MouseButton::Right };
		mouseAim.deviceType = DeviceType::KeyboardMouse;
		Bind(Action::AimItem, mouseAim);

		Binding padAim = mouseAim;
		padAim.bindingValue = ButtonBinding{ GamePadAnalogCode::LeftTrigger };
		padAim.deviceType = DeviceType::GamePad;
		Bind(Action::AimItem, padAim);
	}

	// 十字キーの上は、UIマップでは項目選択、プレイヤーマップでは左手のライターに使う。
	{
		Binding keyToggleLighter;
		keyToggleLighter.actionMap = ActionMap::Player;
		keyToggleLighter.actionType = ActionType::Button;
		keyToggleLighter.bindingValue = ButtonBinding{ KeyCode::L };
		keyToggleLighter.deviceType = DeviceType::KeyboardMouse;
		Bind(Action::ToggleLighter, keyToggleLighter);

		Binding padToggleLighter;
		padToggleLighter.actionMap = ActionMap::Player;
		padToggleLighter.actionType = ActionType::Button;
		padToggleLighter.bindingValue = ButtonBinding{ GamePadButton::Up };
		padToggleLighter.deviceType = DeviceType::GamePad;
		Bind(Action::ToggleLighter, padToggleLighter);
	}

	//マウスホイールとゲームパッド左右で所持スロットを切り替える
	{
		Binding mouseSelectItem;
		mouseSelectItem.actionMap = ActionMap::Player;
		mouseSelectItem.actionType = ActionType::Axis;
		mouseSelectItem.bindingValue = AxisBinding{ MouseAxis::Wheel, MouseAxis::Wheel };
		mouseSelectItem.deviceType = DeviceType::KeyboardMouse;
		Bind(Action::SelectItemSlot, mouseSelectItem);

		// 十字キーを軸として読むと押している間ずっと値が入り、毎フレーム切り替わってしまう。
		// 1回押すごとに1スロットだけ動かすため、前後を別々のボタンアクションにしてトリガーで判定する。
		Binding padSelectPreviousItem;
		padSelectPreviousItem.actionMap = ActionMap::Player;
		padSelectPreviousItem.actionType = ActionType::Button;
		padSelectPreviousItem.bindingValue = ButtonBinding{ GamePadButton::LeftButton };
		padSelectPreviousItem.deviceType = DeviceType::GamePad;
		Bind(Action::SelectPreviousItemSlot, padSelectPreviousItem);

		Binding padSelectNextItem;
		padSelectNextItem.actionMap = ActionMap::Player;
		padSelectNextItem.actionType = ActionType::Button;
		padSelectNextItem.bindingValue = ButtonBinding{ GamePadButton::RightButton };
		padSelectNextItem.deviceType = DeviceType::GamePad;
		Bind(Action::SelectNextItemSlot, padSelectNextItem);
	}

	//リーン
	// 左右を1本の軸にまとめ、両方を同時に押した場合は打ち消し合って直立に戻るようにする。
	{
		Binding keyLean;
		keyLean.actionMap = ActionMap::Player;
		keyLean.actionType = ActionType::Axis;
		keyLean.bindingValue = AxisBinding{ KeyCode::Q, KeyCode::E };
		keyLean.deviceType = DeviceType::KeyboardMouse;
		Bind(Action::Lean, keyLean);

		Binding padLean;
		padLean.actionMap = ActionMap::Player;
		padLean.actionType = ActionType::Axis;
		padLean.bindingValue = AxisBinding{ GamePadButton::LeftShoulder, GamePadButton::RightShoulder };
		padLean.deviceType = DeviceType::GamePad;
		Bind(Action::Lean, padLean);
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

		Binding movementKeyVerticalSelection = keyVerticalSelection;
		movementKeyVerticalSelection.bindingValue = AxisBinding{ KeyCode::W, KeyCode::S };
		Bind(Action::SelectVertical, movementKeyVerticalSelection);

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

	// 開いたポーズ画面はUIマップで操作するため、Tabとマイナスを開閉の両方に割り当てる。
	{
		Binding pauseKey;
		pauseKey.actionMap = ActionMap::Player;
		pauseKey.actionType = ActionType::Button;
		pauseKey.bindingValue = ButtonBinding{ KeyCode::TabKey };
		pauseKey.deviceType = DeviceType::KeyboardMouse;
		Bind(Action::OpenPause, pauseKey);

		pauseKey.actionMap = ActionMap::UI;
		Bind(Action::ClosePause, pauseKey);
		pauseKey.bindingValue = ButtonBinding{ KeyCode::EscapeKey };
		Bind(Action::ClosePause, pauseKey);

		Binding pauseButton;
		pauseButton.actionMap = ActionMap::Player;
		pauseButton.actionType = ActionType::Button;
		pauseButton.bindingValue = ButtonBinding{ GamePadButton::Back };
		pauseButton.deviceType = DeviceType::GamePad;
		Bind(Action::OpenPause, pauseButton);

		pauseButton.actionMap = ActionMap::UI;
		Bind(Action::ClosePause, pauseButton);
		pauseButton.bindingValue = ButtonBinding{ GamePadButton::B };
		Bind(Action::ClosePause, pauseButton);
	}
}
void InputAction::Bind(Action action, const Binding& binding)
{
	sBindings[action].push_back(binding);
}

const std::vector<InputAction::Binding>* InputAction::FindEnabledBindings(Action action)
{
	if (!sIsEnabled)return nullptr;
	auto it = sBindings.find(action);
	if (it == sBindings.end())return nullptr;

	return &it->second;
}

IInputDevice* InputAction::ResolveBindingDevice(const Binding& binding, ActionType actionType)
{
	IInputDevice* device = sInputSystem->GetDevice(binding.deviceType);

	if (!device) return nullptr;
	// UI操作中にゲーム操作が反応しないよう、現在のアクションマップ以外のバインドは読まない。
	if (binding.actionMap != sCurrentActionMap)return nullptr;
	// 操作していないデバイスの入力で、表示中の操作ガイドと異なる反応をしないようにする。
	if (binding.deviceType != sInputSystem->GetActiveDevice()) return nullptr;
	if (binding.actionType != actionType) return nullptr;

	return device;
}

template <typename ButtonQuery>
bool InputAction::IsAnyButtonActive(Action action, ButtonQuery isButtonActive)
{
	const std::vector<Binding>* bindings = FindEnabledBindings(action);
	if (!bindings)return false;

	for (const Binding& b : *bindings)
	{
		IInputDevice* device = ResolveBindingDevice(b, ActionType::Button);
		if (!device) continue;

		if (const ButtonBinding* button = std::get_if<ButtonBinding>(&b.bindingValue))
		if (isButtonActive(*device, button->key))
		{
			return true;
		}
	}

	return false;
}

bool InputAction::Pressed(Action action)
{
	return IsAnyButtonActive(action, [](const IInputDevice& device, const BindingType& key) { return device.IsPressed(key); });
}

bool InputAction::Triggered(Action action)
{
	return IsAnyButtonActive(action, [](const IInputDevice& device, const BindingType& key) { return device.IsTriggered(key); });
}

bool InputAction::Released(Action action)
{
	return IsAnyButtonActive(action, [](const IInputDevice& device, const BindingType& key) { return device.IsReleased(key); });
}

float InputAction::GetAxis(Action action)
{
	const std::vector<Binding>* bindings = FindEnabledBindings(action);
	if (!bindings)return 0.0f;

	float axisValue = 0.0f;

	for (const Binding& b : *bindings)
	{
		IInputDevice* device = ResolveBindingDevice(b, ActionType::Axis);
		if (!device) continue;

		if (const AxisBinding* button = std::get_if<AxisBinding>(&b.bindingValue))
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
	const std::vector<Binding>* bindings = FindEnabledBindings(action);
	if (!bindings)return out;

	for (const Binding& b : *bindings)
	{
		IInputDevice* device = ResolveBindingDevice(b, ActionType::Vector2);
		if (!device) continue;

		if (const Vector2Binding* button = std::get_if<Vector2Binding>(&b.bindingValue))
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
	sPendingActionMap.reset();
}
