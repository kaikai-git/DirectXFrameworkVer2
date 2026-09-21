#include "TitleMenuController.h"

#include "Button.h"
#include "GameObject.h"
#include "InputAction.h"
#include "PlatformWindows.h"
#include "SceneManager.h"
#include "FadeBehaviour.h"
#include "RectTransform.h"
#include "Image.h"

#include <cmath>
#include <iostream>
namespace
{
	SCENE_NAME gameScene = SCENE_NAME::TEST;	//スタートボタンの押下後に遷移するシーン
}
TitleMenuController::TitleMenuController(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
}

void TitleMenuController::Start()
{
	//タイトル画面ではUI操作用の入力割り当てを使用する
	InputAction::ChangeActionMap(UI);

	//スタートボタンの参照を取得
	if (mStartButtonObject.Resolve())
	{
		GameObject* startButtonObject = mStartButtonObject.Get();

		mStartButton = startButtonObject->GetComponent<Button>();
		mStartButtonRect = startButtonObject->GetComponent<RectTransform>();
	}
	else
	{
		std::cout << "StartButtonObject is not resolved." << std::endl;
	}

	//終了ボタンの参照を取得
	if (mExitButtonObject.Resolve())
	{
		GameObject* exitButtonObject = mExitButtonObject.Get();

		mExitButton = exitButtonObject->GetComponent<Button>();
		mExitButtonRect = exitButtonObject->GetComponent<RectTransform>();
	}
	else
	{
		std::cout << "ExitButtonObject is not resolved." << std::endl;
	}

	//フェード用UIの参照を取得
	if (mFadeOverlayObject.Resolve())
	{
		GameObject* fadeObject = mFadeOverlayObject.Get();

		mTitleFade = fadeObject->GetComponent<FadeBehaviour>();
	}
	else
	{
		std::cout << "FadeOverlayObject is not resolved." << std::endl;
	}

	//選択中の項目を示す矢印の参照を取得

	if (mSelectionArrowObject.Resolve())
	{
		GameObject* mSelectionArrow = mSelectionArrowObject.Get();

		mSelectionArrowRect = mSelectionArrow->GetComponent<RectTransform>();

		mSelectionArrowImage = mSelectionArrow->GetComponent<Image>();
	}
	else
	{
		std::cout << "SelectionArrowObject is not resolved." << std::endl;
	}

	

	// シーンデータの参照切れがあっても、タイトルの起動時にヌル参照で停止しないよう確認する。

	mStartButton->AddOnClickListener([this]
		{
			BeginStartTransition();
		});
	

	
	mExitButton->AddOnClickListener([]
		{
			PostQuitMessage(0);
		});
	

	//タイトル表示時は「初めから」を最初の選択項目にする
	SelectButton(0);
}

void TitleMenuController::Update(float)
{
	if (mIsTransitioning) return;
	UpdateButtonSelection();
}

void TitleMenuController::DrawUI(Renderer* renderer)
{
	if (!renderer ||
		!mSelectionArrowRect ||
		!mSelectionArrowImage)
	{
		return;
	}

	// 遷移開始時はボタンを無効化して選択状態が解除されるため、矢印も隠して参照先のない位置計算を防ぐ。
	if (mIsTransitioning)
	{
		mSelectionArrowImage->SetEnable(false);
		return;
	}

	RectTransform* selectedRect = nullptr;

	// 現在選択されているボタンを取得する
	if (mStartButton && mStartButton->GetSelected())
	{
		selectedRect = mStartButtonRect;
	}
	else if (mExitButton && mExitButton->GetSelected())
	{
		selectedRect = mExitButtonRect;
	}

	if (!selectedRect)
	{
		mSelectionArrowImage->SetEnable(false);
		return;
	}

	mSelectionArrowImage->SetEnable(true);

	constexpr float ArrowGap = 16.0f;

	// 選択中のボタンの情報を取得する
	const auto& position = selectedRect->GetAnchoredPosition();
	const auto& size = selectedRect->GetSize();
	const auto& pivot = selectedRect->GetPivot();

	const auto& arrowSize = mSelectionArrowRect->GetSize();

	// 矢印の右端を基準にしてボタンの左側へ配置する
	mSelectionArrowRect->SetPivot({ 1.0f, 0.0f });

	// 矢印の位置をボタンの左側に設定する
	mSelectionArrowRect->SetAnchoredPosition(
		{
			position.x - size.x * pivot.x - ArrowGap,
			position.y - size.y * pivot.y + (size.y - arrowSize.y) * 0.5f
		});
}

/**
 * @brief Startボタンを無効化してフェード開始を依頼し、完了後にゲームシーンへ遷移する
 */
void TitleMenuController::BeginStartTransition()
{
	if (mIsTransitioning)
	{
		return;
	}

	mIsTransitioning = true;
	if (mStartButton)
	{
		mStartButton->SetInteractable(false);
	}
	if (mExitButton)
	{
		mExitButton->SetInteractable(false);
	}

	if (mTitleFade && mTitleFade->BeginFadeOut([]
		{
			SceneManager::GetInstance().RequestChangeScene(gameScene);
		}, FadeType::FadeOut))
	{
		return;
	}

	// フェード用UIが欠けていても、Start操作から先へ進めなくならないようにする。
	SceneManager::GetInstance().RequestChangeScene(gameScene);
}

void TitleMenuController::SelectButton(int buttonIndex)
{
	constexpr int ButtonCount = 2;
	mSelectedButtonIndex = (buttonIndex % ButtonCount + ButtonCount) % ButtonCount;

	if (mStartButton)
	{
		mStartButton->SetSelected(mSelectedButtonIndex == 0);
	}

	if (mExitButton)
	{
		mExitButton->SetSelected(mSelectedButtonIndex == 1);
	}
}

void TitleMenuController::UpdateButtonSelection()
{
	if (!mStartButton || !mExitButton)
	{
		return;
	}

	//マウスで選択された場合は、キーボード操作の選択位置も同期する
	if (mStartButton->GetSelected())
	{
		mSelectedButtonIndex = 0;
	}
	else if (mExitButton->GetSelected())
	{
		mSelectedButtonIndex = 1;
	}

	const float verticalInput = InputAction::GetAxis(SELECT_VERTICAL);
	const bool wasNeutral = std::fabs(mPreviousVerticalInput) <= 0.5f;
	const bool movedUp = wasNeutral && verticalInput < -0.5f;
	const bool movedDown = wasNeutral && verticalInput > 0.5f;

	if (movedUp)
	{
		SelectButton(mSelectedButtonIndex - 1);
	}
	else if (movedDown)
	{
		SelectButton(mSelectedButtonIndex + 1);
	}

	mPreviousVerticalInput = verticalInput;
}

void TitleMenuController::DebugComponent()
{
	mStartButtonObject.DebugGUI("Start Button Object");
	mExitButtonObject.DebugGUI("Exit Button Object");
	mFadeOverlayObject.DebugGUI("Fade Overlay Object");
	mSelectionArrowObject.DebugGUI("Selection Arrow Object");
}

void TitleMenuController::LoadComponent(const nlohmann::json& compJson)
{
	mStartButtonObject.SetUUID(compJson.value("StartButtonObject", ""));
	mExitButtonObject.SetUUID(compJson.value("ExitButtonObject", ""));
	mFadeOverlayObject.SetUUID(compJson.value("FadeOverlayObject", ""));
	mSelectionArrowObject.SetUUID(compJson.value("SelectionArrowObject", ""));
}

nlohmann::json TitleMenuController::SaveComponent()
{
	return
	{
		{ "StartButtonObject", mStartButtonObject.GetUUID() },
		{ "ExitButtonObject", mExitButtonObject.GetUUID() },
		{ "FadeOverlayObject", mFadeOverlayObject.GetUUID() },
		{ "SelectionArrowObject", mSelectionArrowObject.GetUUID() }
	};
}
