#include "CursorLock.h"

#include "InputSystem.h"
#include "InputAction.h"
#include "WindowManager.h"

namespace
{
	bool lockRequested = false;
	bool isLocked = false;
	bool isTemporarilyUnlocked = false;

	/**
	 * @brief 自分が有効化したカーソル固定だけを解除する
	 */
	void UnlockCursor()
	{
		if (!isLocked)
		{
			return;
		}

		ClipCursor(nullptr);
		ShowCursor(TRUE);
		isLocked = false;
	}
}

void CursorLock::RequestLock()
{
	lockRequested = true;
}

/**
 * @brief ゲーム操作の入力先へだけ固定を許し、メニュー操作へ切り替わったらカーソルを解放する
 * @param allowed 実行状態とフォーカスが固定を許すか
 */
void CursorLock::Update(bool allowed)
{
	allowed = allowed && InputAction::GetCurrentActionMap() == ActionMap::Player;
	const bool requestedThisFrame = lockRequested;
	// 要求を毎フレーム消費し、シーン遷移や死亡演出で止まった要求が固定を残さないようにする。
	lockRequested = false;

	InputSystem* inputSystem = InputSystem::GetCurrent();
	IInputDevice* keyboardMouse = inputSystem ? inputSystem->GetDevice(DeviceType::KeyboardMouse) : nullptr;
	if (allowed && isLocked && keyboardMouse && keyboardMouse->IsTriggered(KeyCode::EscapeKey))
	{
		isTemporarilyUnlocked = true;
	}
	// Esc解除を同じフレームのクリックで取り消さないよう、再固定判定はEsc操作がない場合だけ行う。
	else if (allowed && isTemporarilyUnlocked && requestedThisFrame && keyboardMouse &&
		keyboardMouse->IsTriggered(MouseButton::Left))
	{
		isTemporarilyUnlocked = false;
	}

	const bool shouldLock = allowed && requestedThisFrame && !isTemporarilyUnlocked;
	if (!shouldLock)
	{
		UnlockCursor();
		return;
	}

	WindowManager* focusedWindow = WindowManager::GetFocusedWindow();
	if (!focusedWindow || focusedWindow->GetWindowType() != WindowType::Game)
	{
		UnlockCursor();
		return;
	}

	if (!isLocked)
	{
		// ShowCursorは内部カウンタ式のため、状態遷移時だけ呼んで表示回数のずれを防ぐ。
		ShowCursor(FALSE);
		isLocked = true;
	}

	RECT clientRect{};
	HWND windowHandle = focusedWindow->GetWindowHandle();
	POINT topLeft{};
	POINT bottomRight{};
	if (!GetClientRect(windowHandle, &clientRect))
	{
		UnlockCursor();
		return;
	}

	// ClipCursorには画面座標を渡すため、クライアント中央の範囲をスクリーン座標へ変換する。
	topLeft = { (clientRect.left + clientRect.right) / 2 - 2,
		(clientRect.top + clientRect.bottom) / 2 - 2 };
	bottomRight = { topLeft.x + 4, topLeft.y + 4 };
	if (!ClientToScreen(windowHandle, &topLeft) || !ClientToScreen(windowHandle, &bottomRight))
	{
		UnlockCursor();
		return;
	}

	// Raw Inputで視点を回すため、カーソルはUIへ届かないクライアント領域中央の小範囲に留める。
	const RECT clipRect{ topLeft.x, topLeft.y, bottomRight.x, bottomRight.y };
	if (!ClipCursor(&clipRect))
	{
		UnlockCursor();
	}
}

void CursorLock::Release()
{
	UnlockCursor();
	lockRequested = false;
	isTemporarilyUnlocked = false;
}
