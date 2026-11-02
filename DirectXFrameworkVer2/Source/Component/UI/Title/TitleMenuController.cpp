#include "TitleMenuController.h"

#include "Button.h"
#include "GameObject.h"
#include "InputAction.h"
#include "PlatformWindows.h"
#include "SceneManager.h"
#include "Component/UI/FadeBehaviour.h"
#include "RectTransform.h"
#include "Image.h"

#include <cmath>
#include <iostream>
namespace
{
	SceneName gameScene = SceneName::Alpha;	//スタートボタンの押下後に遷移するシーン
	constexpr float TitleStartFadeDurationSeconds = 1.5f;	// タイトルからゲームへ移動する際のフェード時間
}
/**
 * @brief タイトル画面の参照先をInspectorとシーン保存の共通Propertyへ登録する
 * @param owner このComponentを所有するGameObject
 * @param updateOrder 更新順序
 */
TitleMenuController::TitleMenuController(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
	RegisterGameObjectProperty("StartButtonObject", "Start Button Object", mStartButtonObject);
	RegisterGameObjectProperty("ExitButtonObject", "Exit Button Object", mExitButtonObject);
	RegisterGameObjectProperty("FadeOverlayObject", "Fade Overlay Object", mFadeOverlayObject);
	RegisterGameObjectProperty("SelectionArrowObject", "Selection Arrow Object", mSelectionArrowObject);

}

/**
 * @brief 登録済みUUIDを実際のUI部品へ解決し、存在するボタンだけに操作を設定する
 */
void TitleMenuController::StartRuntime()
{
	//タイトル画面ではUI操作用の入力割り当てを使用する
	InputAction::ChangeActionMap(ActionMap::UI);

	//スタートボタンの参照を取得
	if (GameObject* startButtonObject = mStartButtonObject.Get())
	{
		mStartButton = startButtonObject->GetComponent<Button>();
		mStartButtonRect = startButtonObject->GetComponent<RectTransform>();
	}
	else
	{
		std::cout << "StartButtonObject is not resolved." << std::endl;
	}

	//終了ボタンの参照を取得
	if (GameObject* exitButtonObject = mExitButtonObject.Get())
	{
		mExitButton = exitButtonObject->GetComponent<Button>();
		mExitButtonRect = exitButtonObject->GetComponent<RectTransform>();
	}
	else
	{
		std::cout << "ExitButtonObject is not resolved." << std::endl;
	}

	//フェード用UIの参照を取得
	if (GameObject* fadeObject = mFadeOverlayObject.Get())
	{
		mTitleFade = fadeObject->GetComponent<FadeBehaviour>();
	}
	else
	{
		std::cout << "FadeOverlayObject is not resolved." << std::endl;
	}

	//選択中の項目を示す矢印の参照を取得

	if (GameObject* selectionArrow = mSelectionArrowObject.Get())
	{
		mSelectionArrowRect = selectionArrow->GetComponent<RectTransform>();

		mSelectionArrowImage = selectionArrow->GetComponent<Image>();
	}
	else
	{
		std::cout << "SelectionArrowObject is not resolved." << std::endl;
	}

	

	// シーンデータの参照切れがあっても、タイトルの起動時にヌル参照で停止しないよう確認する。
	if (mStartButton)
	{
		mStartButton->AddOnClickListener([this]
			{
				BeginStartTransition();
			});
	}
	if (mExitButton)
	{
		mExitButton->AddOnClickListener([]
			{
				PostQuitMessage(0);
			});
	}

	//タイトル表示時は「初めから」を最初の選択項目にする
	SelectButton(0);
}

void TitleMenuController::UpdateRuntime(float)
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
		mSelectionArrowImage->SetEnabled(false);
		return;
	}

	RectTransform* selectedRect = nullptr;

	// 現在選択されているボタンを取得する
	if (mStartButton && mStartButton->IsSelected())
	{
		selectedRect = mStartButtonRect;
	}
	else if (mExitButton && mExitButton->IsSelected())
	{
		selectedRect = mExitButtonRect;
	}

	if (!selectedRect)
	{
		mSelectionArrowImage->SetEnabled(false);
		return;
	}

	mSelectionArrowImage->SetEnabled(true);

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

	if (mTitleFade && mTitleFade->RequestFade([]
		{
			SceneManager::GetInstance().RequestChangeScene(gameScene);
		}, FadeType::FadeOut, TitleStartFadeDurationSeconds))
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
	if (mStartButton->IsSelected())
	{
		mSelectedButtonIndex = 0;
	}
	else if (mExitButton->IsSelected())
	{
		mSelectedButtonIndex = 1;
	}

	const float verticalInput = InputAction::GetAxis(Action::SelectVertical);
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
