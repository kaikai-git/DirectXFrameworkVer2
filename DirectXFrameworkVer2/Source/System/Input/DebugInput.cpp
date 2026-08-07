#include "DebugInput.h"

DebugInput* DebugInput::m_Instance = {};
bool DebugInput::isEnabled = false;

void DebugInput::Create()
{
	if (m_Instance)return;
	m_Instance = new DebugInput;

	m_Instance->VibrationTime = 0;
}

void DebugInput::Update()
{
	//1フレーム前の入力を記録しておく
	for (int i = 0; i < 256; i++) { m_Instance->keyState_old[i] = m_Instance->keyState[i]; }
	m_Instance->controllerState_old = m_Instance->controllerState;

	//キー入力を更新
	BOOL hr = GetKeyboardState(m_Instance->keyState);

	//コントローラー入力を更新(XInput)
	XInputGetState(0, &(m_Instance->controllerState));

	//振動継続時間をカウント
	if (m_Instance->VibrationTime > 0) {
		m_Instance->VibrationTime--;
		if (m_Instance->VibrationTime == 0) { //振動継続時間が経った時に振動を止める
			XINPUT_VIBRATION vibration;
			ZeroMemory(&vibration, sizeof(XINPUT_VIBRATION));
			vibration.wLeftMotorSpeed = 0;
			vibration.wRightMotorSpeed = 0;
			XInputSetState(0, &vibration);
		}
	}
}

void DebugInput::Release()
{
	//振動を終了させる
	XINPUT_VIBRATION vibration;
	ZeroMemory(&vibration, sizeof(XINPUT_VIBRATION));
	vibration.wLeftMotorSpeed = 0;
	vibration.wRightMotorSpeed = 0;
	XInputSetState(0, &vibration);

	//解放
	if (m_Instance)
	{
		delete m_Instance;
		m_Instance = NULL;
	}
}

//キー入力
bool DebugInput::GetKeyPress(int key) //プレス
{
	if (!isEnabled)return false;
	return m_Instance->keyState[key] & 0x80;
}
bool DebugInput::GetKeyTrigger(int key) //トリガー
{
	if (!isEnabled)return false;
	return (m_Instance->keyState[key] & 0x80) && !(m_Instance->keyState_old[key] & 0x80);
}
bool DebugInput::GetKeyRelease(int key) //リリース
{
	if (!isEnabled)return false;
	return !(m_Instance->keyState[key] & 0x80) && (m_Instance->keyState_old[key] & 0x80);
}

//左アナログスティック
DirectX::XMFLOAT2 DebugInput::GetLeftAnalogStick(void)
{
	if (!isEnabled)return DirectX::XMFLOAT2(0.0f, 0.0f);
	SHORT x = m_Instance->controllerState.Gamepad.sThumbLX; // -32768～32767
	SHORT y = m_Instance->controllerState.Gamepad.sThumbLY; // -32768～32767

	DirectX::XMFLOAT2 res = {};
	res.x = x / 32767.0f; //-1～1
	res.y = y / 32767.0f; //-1～1
	return res;
}
//右アナログスティック
DirectX::XMFLOAT2 DebugInput::GetRightAnalogStick(void)
{
	if (!isEnabled)return DirectX::XMFLOAT2(0.0f, 0.0f);
	SHORT x = m_Instance->controllerState.Gamepad.sThumbRX; // -32768～32767
	SHORT y = m_Instance->controllerState.Gamepad.sThumbRY; // -32768～32767

	DirectX::XMFLOAT2 res = {};
	res.x = x / 32767.0f; //-1～1
	res.y = y / 32767.0f; //-1～1
	return res;
}

//左トリガー
float DebugInput::GetLeftTrigger(void)
{
	if (!isEnabled)return 0.0f;
	BYTE t = m_Instance->controllerState.Gamepad.bLeftTrigger; // 0～255
	return t / 255.0f;
}
//右トリガー
float DebugInput::GetRightTrigger(void)
{
	if (!isEnabled)return 0.0f;
	BYTE t = m_Instance->controllerState.Gamepad.bRightTrigger; // 0～255
	return t / 255.0f;
}

//ボタン入力
bool DebugInput::GetButtonPress(WORD btn) //プレス
{
	if (!isEnabled)return false;
	return (m_Instance->controllerState.Gamepad.wButtons & btn) != 0;
}
bool DebugInput::GetButtonTrigger(WORD btn) //トリガー
{
	if (!isEnabled)return false;
	return (m_Instance->controllerState.Gamepad.wButtons & btn) != 0 && (m_Instance->controllerState_old.Gamepad.wButtons & btn) == 0;
}
bool DebugInput::GetButtonRelease(WORD btn) //リリース
{
	if (!isEnabled)return false;
	return (m_Instance->controllerState.Gamepad.wButtons & btn) == 0 && (m_Instance->controllerState_old.Gamepad.wButtons & btn) != 0;
}

//振動
void DebugInput::SetVibration(int frame, float powor)
{
	// XINPUT_VIBRATION構造体のインスタンスを作成
	XINPUT_VIBRATION vibration;
	ZeroMemory(&vibration, sizeof(XINPUT_VIBRATION));

	// モーターの強度を設定（0～65535）
	vibration.wLeftMotorSpeed = (WORD)(powor * 65535.0f);
	vibration.wRightMotorSpeed = (WORD)(powor * 65535.0f);
	XInputSetState(0, &vibration);

	//振動継続時間を代入
	m_Instance->VibrationTime = frame;
}
