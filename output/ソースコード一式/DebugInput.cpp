#include "DebugInput.h"

DebugInput* DebugInput::sInstance = {};
bool DebugInput::sIsEnabled = false;

void DebugInput::Create()
{
	if (sInstance)return;
	sInstance = new DebugInput;

	sInstance->mVibrationTime = 0;
}

void DebugInput::Update()
{
	//1フレーム前の入力を記録しておく
	for (int i = 0; i < 256; i++) { sInstance->mPrevKeyState[i] = sInstance->mKeyState[i]; }
	sInstance->mPrevControllerState = sInstance->mControllerState;

	//キー入力を更新
	BOOL hr = GetKeyboardState(sInstance->mKeyState);

	//コントローラー入力を更新(XInput)
	XInputGetState(0, &(sInstance->mControllerState));

	//振動継続時間をカウント
	if (sInstance->mVibrationTime > 0) {
		sInstance->mVibrationTime--;
		if (sInstance->mVibrationTime == 0) { //振動継続時間が経った時に振動を止める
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
	if (sInstance)
	{
		delete sInstance;
		sInstance = NULL;
	}
}

//キー入力
bool DebugInput::GetKeyPress(int key) //プレス
{
	if (!sIsEnabled)return false;
	return sInstance->mKeyState[key] & 0x80;
}
bool DebugInput::GetKeyTrigger(int key) //トリガー
{
	if (!sIsEnabled)return false;
	return (sInstance->mKeyState[key] & 0x80) && !(sInstance->mPrevKeyState[key] & 0x80);
}
bool DebugInput::GetKeyRelease(int key) //リリース
{
	if (!sIsEnabled)return false;
	return !(sInstance->mKeyState[key] & 0x80) && (sInstance->mPrevKeyState[key] & 0x80);
}

//左アナログスティック
DirectX::XMFLOAT2 DebugInput::GetLeftAnalogStick(void)
{
	if (!sIsEnabled)return DirectX::XMFLOAT2(0.0f, 0.0f);
	SHORT x = sInstance->mControllerState.Gamepad.sThumbLX; // -32768～32767
	SHORT y = sInstance->mControllerState.Gamepad.sThumbLY; // -32768～32767

	DirectX::XMFLOAT2 res = {};
	res.x = x / 32767.0f; //-1～1
	res.y = y / 32767.0f; //-1～1
	return res;
}
//右アナログスティック
DirectX::XMFLOAT2 DebugInput::GetRightAnalogStick(void)
{
	if (!sIsEnabled)return DirectX::XMFLOAT2(0.0f, 0.0f);
	SHORT x = sInstance->mControllerState.Gamepad.sThumbRX; // -32768～32767
	SHORT y = sInstance->mControllerState.Gamepad.sThumbRY; // -32768～32767

	DirectX::XMFLOAT2 res = {};
	res.x = x / 32767.0f; //-1～1
	res.y = y / 32767.0f; //-1～1
	return res;
}

//左トリガー
float DebugInput::GetLeftTrigger(void)
{
	if (!sIsEnabled)return 0.0f;
	BYTE t = sInstance->mControllerState.Gamepad.bLeftTrigger; // 0～255
	return t / 255.0f;
}
//右トリガー
float DebugInput::GetRightTrigger(void)
{
	if (!sIsEnabled)return 0.0f;
	BYTE t = sInstance->mControllerState.Gamepad.bRightTrigger; // 0～255
	return t / 255.0f;
}

//ボタン入力
bool DebugInput::GetButtonPress(WORD btn) //プレス
{
	if (!sIsEnabled)return false;
	return (sInstance->mControllerState.Gamepad.wButtons & btn) != 0;
}
bool DebugInput::GetButtonTrigger(WORD btn) //トリガー
{
	if (!sIsEnabled)return false;
	return (sInstance->mControllerState.Gamepad.wButtons & btn) != 0 && (sInstance->mPrevControllerState.Gamepad.wButtons & btn) == 0;
}
bool DebugInput::GetButtonRelease(WORD btn) //リリース
{
	if (!sIsEnabled)return false;
	return (sInstance->mControllerState.Gamepad.wButtons & btn) == 0 && (sInstance->mPrevControllerState.Gamepad.wButtons & btn) != 0;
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
	sInstance->mVibrationTime = frame;
}
