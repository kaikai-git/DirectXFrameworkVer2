#include "VerticalButtonMenu.h"

#include "Button.h"
#include "InputAction.h"

#include <algorithm>
#include <cmath>

void VerticalButtonMenu::SetButtons(std::vector<Button*> buttons)
{
	mButtons = std::move(buttons);
}

void VerticalButtonMenu::Select(int buttonIndex)
{
	const int buttonCount = static_cast<int>(mButtons.size());
	if (buttonCount == 0)
	{
		return;
	}

	// C++の剰余は負の値を返すため、先頭より上へ移動しても末尾へ回り込むよう正の範囲へ補正する。
	mSelectedIndex = (buttonIndex % buttonCount + buttonCount) % buttonCount;

	for (int index = 0; index < buttonCount; ++index)
	{
		if (mButtons[index])
		{
			mButtons[index]->SetSelected(index == mSelectedIndex);
		}
	}
}

void VerticalButtonMenu::Update()
{
	// 参照切れのボタンがあると選択位置と表示がずれるため、メニュー操作を受け付けない。
	if (std::find(mButtons.begin(), mButtons.end(), nullptr) != mButtons.end())
	{
		return;
	}

	//マウスで選択された場合は、キーボード操作の選択位置も同期する
	for (int index = 0; index < static_cast<int>(mButtons.size()); ++index)
	{
		if (mButtons[index]->IsSelected())
		{
			mSelectedIndex = index;
			break;
		}
	}

	// スティックを倒し続けても選択が流れないよう、中立を経由した入力だけを一回の移動として扱う。
	constexpr float AxisThreshold = 0.5f;
	const float verticalInput = InputAction::GetAxis(Action::SelectVertical);
	const bool wasNeutral = std::fabs(mPreviousVerticalInput) <= AxisThreshold;
	const bool movedUp = wasNeutral && verticalInput < -AxisThreshold;
	const bool movedDown = wasNeutral && verticalInput > AxisThreshold;

	if (movedUp)
	{
		Select(mSelectedIndex - 1);
	}
	else if (movedDown)
	{
		Select(mSelectedIndex + 1);
	}

	mPreviousVerticalInput = verticalInput;
}
