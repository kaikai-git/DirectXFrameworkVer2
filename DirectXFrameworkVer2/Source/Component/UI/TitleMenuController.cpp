#include "TitleMenuController.h"

#include "Button.h"
#include "GameObject.h"
#include "InputAction.h"
#include "PlatformWindows.h"
#include "SceneManager.h"
#include "FadeBehaviour.h"

#include <cmath>
#include <iostream>
namespace
{
	SCENE_NAME gameScene = SCENE_NAME::TEST;	//スタートボタンの押下後に遷移するシーン
}
TitleMenuController::TitleMenuController(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
	componentName = "TitleMenuController";
}

void TitleMenuController::Start()
{
	//タイトル画面ではUI操作用の入力割り当てを使用する
	InputAction::ChangeActionMap(UI);

	if (mStartButtonObject.Resolve())
	{
		mStartButton = mStartButtonObject.Get()->GetComponent<Button>();
	}

	if (mExitButtonObject.Resolve())
	{
		mExitButton = mExitButtonObject.Get()->GetComponent<Button>();
	}
	if (mFadeOverlayObject.Resolve())
	{
		mTitleFade = mFadeOverlayObject.Get()->GetComponent<FadeBehaviour>();
	}

	if (!mStartButton || !mExitButton)
	{
		std::cerr << "TitleMenuController: Button reference could not be resolved." << std::endl;
		return;
	}
	if (!mTitleFade)
	{
		std::cerr << "TitleMenuController: Fade component could not be resolved." << std::endl;
		return;

	}

	//スタートボタンと終了ボタンのクリック処理を登録する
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
	UpdateButtonSelection();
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
}

void TitleMenuController::LoadComponent(const nlohmann::json& compJson)
{
	mStartButtonObject.SetUUID(compJson.value("StartButtonObject", ""));
	mExitButtonObject.SetUUID(compJson.value("ExitButtonObject", ""));
	mFadeOverlayObject.SetUUID(compJson.value("FadeOverlayObject", ""));
}

nlohmann::json TitleMenuController::SaveComponent()
{
	return
	{
		{ "Type", componentName },
		{ "StartButtonObject", mStartButtonObject.GetUUID() },
		{ "ExitButtonObject", mExitButtonObject.GetUUID() },
		{ "FadeOverlayObject", mFadeOverlayObject.GetUUID() }
	};
}
