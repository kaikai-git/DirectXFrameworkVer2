#include "VerticalButtonMenu.h"

#include "Button.h"
#include "GameObject.h"
#include "Image.h"
#include "InputAction.h"
#include "RectTransform.h"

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

void VerticalButtonMenu::SetSelectionArrow(GameObject* arrowObject)
{
	mSelectionArrowRect = arrowObject ? arrowObject->GetComponent<RectTransform>() : nullptr;
	mSelectionArrowImage = arrowObject ? arrowObject->GetComponent<Image>() : nullptr;
}

void VerticalButtonMenu::UpdateSelectionArrow()
{
	if (!mSelectionArrowRect || !mSelectionArrowImage)
	{
		return;
	}

	RectTransform* selectedRect = nullptr;
	for (Button* button : mButtons)
	{
		if (button && button->IsSelected())
		{
			selectedRect = button->GetOwner()->GetComponent<RectTransform>();
			break;
		}
	}

	// 無効化したボタンは選択が解除されるため、メニューを閉じた後や遷移中は矢印を出さない。
	if (!selectedRect)
	{
		mSelectionArrowImage->SetEnabled(false);
		return;
	}

	mSelectionArrowImage->SetEnabled(true);

	// ボタンの左端と矢印の右端の間に空ける距離
	constexpr float ArrowGap = 16.0f;

	const DirectX::SimpleMath::Vector2& position = selectedRect->GetAnchoredPosition();
	const DirectX::SimpleMath::Vector2& size = selectedRect->GetSize();
	const DirectX::SimpleMath::Vector2& pivot = selectedRect->GetPivot();
	const DirectX::SimpleMath::Vector2& arrowSize = mSelectionArrowRect->GetSize();

	// 矢印の右下を基準点にし、ボタンの左端から隙間だけ離した位置へ右端をそろえる。
	mSelectionArrowRect->SetPivot({ 1.0f, 0.0f });

	// ボタンの基準点の座標からピボット分を引いてボタンの左下を求め、
	// 縦はボタンと矢印の高さの差の半分だけずらして、ボタンの上下中央に矢印をそろえる。
	mSelectionArrowRect->SetAnchoredPosition(
		{
			position.x - size.x * pivot.x - ArrowGap,
			position.y - size.y * pivot.y + (size.y - arrowSize.y) * 0.5f
		});
}

void VerticalButtonMenu::HideSelectionArrow()
{
	if (mSelectionArrowImage)
	{
		mSelectionArrowImage->SetEnabled(false);
	}
}
