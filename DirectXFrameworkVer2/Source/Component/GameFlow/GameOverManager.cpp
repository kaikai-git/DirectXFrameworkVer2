#include "GameOverManager.h"

#include "Source/Component/UI/Button.h"
#include "GameObject.h"
#include "Source/Component/UI/Image.h"
#include "InputAction.h"
#include "Source/Component/Player/PlayerHealth.h"
#include "SceneManager.h"
#include "Component/UI/UIText.h"
#include "Component/UI/FadeBehaviour.h"
#include <algorithm>
#include <cmath>

namespace
{
	constexpr int ButtonCount = 2;
}
/**
 * @brief GameOver画面の参照と調整値をPropertyへ登録する
 * @param owner このComponentを所有するGameObject
 * @param updateOrder 更新順序
 */
GameOverManager::GameOverManager(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
	RegisterGameObjectProperty("PlayerObject", "PlayerObject",mPlayerObject);
	RegisterGameObjectProperty("FadeObject", "FadeObject", mFadeObject);
	RegisterGameObjectProperty("GameOverTitleObject", "Game Over Title Object", mGameOverTitleObject);
	RegisterGameObjectProperty("RetryButtonObject", "Retry Button Object", mRetryButtonObject);
	RegisterGameObjectProperty("TitleButtonObject", "Title Button Object", mTitleButtonObject);
	RegisterFloatProperty("FadeInDuration", "Fade In Duration", mFadeInDuration, 0.05f, 0.01f, 10.0f);
	RegisterFloatProperty("TransitionFadeDuration", "Transition Fade Duration", mTransitionFadeDuration, 0.05f, 0.01f, 10.0f);
	RegisterFloatProperty("OverlayOpacity", "Overlay Opacity", mOverlayOpacity, 0.05f, 0.0f, 1.0f);
}

void GameOverManager::StartRuntime()
{

	GameObject* fadeObject = mFadeObject.Get();
	mFadeBehaviour = fadeObject ? fadeObject->GetComponent<FadeBehaviour>() : nullptr;

	mGameOverTitle = mGameOverTitleObject.Get();
	if (mGameOverTitle)
	{
		if (UIText* titleText = mGameOverTitle->GetComponent<UIText>())
		{
			titleText->SetEnabled(false);
		}
	}

	mRetryButtonGameObject = mRetryButtonObject.Get();
	if (mRetryButtonGameObject)
	{
		mRetryButton = mRetryButtonGameObject->GetComponent<Button>();
		if (Image* image = mRetryButtonGameObject ? mRetryButtonGameObject->GetComponent<Image>() : nullptr)
		{
			image->SetEnabled(false);
		}
		if (UIText* text = mRetryButtonGameObject ? mRetryButtonGameObject->GetComponent<UIText>() : nullptr)
		{
			text->SetEnabled(false);
		}
		if (mRetryButton)
		{
			mRetryButton->SetInteractable(false);
		}
	}

	mTitleButtonGameObject = mTitleButtonObject.Get();
	if (mTitleButtonGameObject)
	{
		if (Image* image = mTitleButtonGameObject ? mTitleButtonGameObject->GetComponent<Image>() : nullptr)
		{
			image->SetEnabled(false);
		}
		if (UIText* text = mTitleButtonGameObject ? mTitleButtonGameObject->GetComponent<UIText>() : nullptr)
		{
			text->SetEnabled(false);
		}

		mTitleButton = mTitleButtonGameObject->GetComponent<Button>();
		if (mTitleButton)
		{
			mTitleButton->SetInteractable(false);
		}
	}

	GameObject* playerObject = mPlayerObject.Get();
	mPlayerHealth = playerObject ? playerObject->GetComponent<PlayerHealth>() : nullptr;

	//ボタンを推した際の処理を登録
	if (mRetryButton)
	{
		mRetryButton->AddOnClickListener([this] { BeginSceneTransition(false); });
	}
	if (mTitleButton)
	{
		mTitleButton->AddOnClickListener([this] { BeginSceneTransition(true); });
	}
}



void GameOverManager::UpdateRuntime(float deltaTime)
{
	if (mPhase == Phase::WaitingForDeath)
	{
		if (!mPlayerHealth || !mPlayerHealth->IsDead())
		{
			return;
		}

		// 死亡後はUI操作へ切り替え、ゲームプレイ中の入力でメニューが動かないようにする。
		InputAction::ChangeActionMap(ActionMap::UI);
		mPhase = Phase::FadingIn;
		mElapsedTime = 0.0f;
		mFadeStartAlpha = 0.0f;
		mFadeTargetAlpha = std::clamp(mOverlayOpacity, 0.0f, 1.0f);
	}

	if (mPhase == Phase::FadingIn)
	{
		mElapsedTime += (std::max)(deltaTime, 0.0f);
		const float duration = (std::max)(mFadeInDuration, 0.01f);
		const float progress = std::clamp(mElapsedTime / duration, 0.0f, 1.0f);

		if (progress >= 1.0f)
		{
			ShowMenu();
			mPhase = Phase::MenuVisible;
		}
		return;
	}

	if (mPhase == Phase::MenuVisible)
	{
		UpdateButtonSelection();
		return;
	}

	if (mPhase == Phase::Transitioning)
	{
		mElapsedTime += (std::max)(deltaTime, 0.0f);
		const float duration = (std::max)(mTransitionFadeDuration, 0.01f);
		const float progress = std::clamp(mElapsedTime / duration, 0.0f, 1.0f);

		if (progress >= 1.0f)
		{
			// リトライは死亡したシーンを作り直し、削除済みの固定テストシーンへ遷移しない。
            SceneManager::GetInstance().RequestChangeScene(
				mReturnToTitle ? SceneName::Title : SceneManager::GetInstance().GetCurrentSceneName());
			mPhase = Phase::TransitionRequested;
		}
	}
}



/**
 * @brief 暗転完了後にタイトルとボタンを表示し、リトライを初期選択にする
 */
void GameOverManager::ShowMenu()
{
	if (UIText* titleText = mGameOverTitle ? mGameOverTitle->GetComponent<UIText>() : nullptr)
	{
		titleText->SetEnabled(true);
	}

	if (mRetryButton)
	{
		if (Image* image = mRetryButtonGameObject->GetComponent<Image>())
		{
			image->SetEnabled(true);
		}
		if (UIText* text = mRetryButtonGameObject->GetComponent<UIText>())
		{
			text->SetEnabled(true);
		}
		mRetryButton->SetInteractable(true);
	}

	if (mTitleButton)
	{
		if (Image* image = mTitleButtonGameObject->GetComponent<Image>())
		{
			image->SetEnabled(true);
		}
		if (UIText* text = mTitleButtonGameObject->GetComponent<UIText>())
		{
			text->SetEnabled(true);
		}
		mTitleButton->SetInteractable(true);
	}

	SelectButton(0);
}

/**
 * @brief キーボード・ゲームパッドの選択位置を更新してButtonへ反映する
 * @param buttonIndex 選択するボタン番号
 */
void GameOverManager::SelectButton(int buttonIndex)
{
	mSelectedButtonIndex = (buttonIndex % ButtonCount + ButtonCount) % ButtonCount;

	if (mRetryButton)
	{
		mRetryButton->SetSelected(mSelectedButtonIndex == 0);
	}
	if (mTitleButton)
	{
		mTitleButton->SetSelected(mSelectedButtonIndex == 1);
	}
}

/**
 * @brief 上下入力を一回ずつ選択へ反映し、マウス選択時は内部位置を同期する
 */
void GameOverManager::UpdateButtonSelection()
{
	if (!mRetryButton || !mTitleButton)
	{
		return;
	}

	if (mRetryButton->IsSelected())
	{
		mSelectedButtonIndex = 0;
	}
	else if (mTitleButton->IsSelected())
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

/**
 * @brief 選択されたシーンへのフェードを開始し、ボタン操作による二重遷移を防ぐ
 * @param returnToTitle タイトル画面へ戻る場合はtrue
 */
void GameOverManager::BeginSceneTransition(bool returnToTitle)
{
	if (mPhase != Phase::MenuVisible)
	{
		return;
	}

	mReturnToTitle = returnToTitle;
	mPhase = Phase::Transitioning;
	mElapsedTime = 0.0f;
	mFadeStartAlpha = mCurrentOverlayAlpha;

	if (mRetryButton)
	{
		mRetryButton->SetInteractable(false);
		mRetryButton->SetSelected(false);
		mRetryButton->SetEnabled(false);
		if (Image* image = mRetryButtonGameObject->GetComponent<Image>())
		{
			image->SetEnabled(false);
		}
		if (UIText* text = mRetryButtonGameObject->GetComponent<UIText>())
		{
			text->SetEnabled(false);
		}
	}

	if (mTitleButton)
	{
		mTitleButton->SetInteractable(false);
		mTitleButton->SetSelected(false);
		mTitleButton->SetEnabled(false);
		if (Image* image = mTitleButtonGameObject->GetComponent<Image>())
		{
			image->SetEnabled(false);
		}
		if (UIText* text = mTitleButtonGameObject->GetComponent<UIText>())
		{
			text->SetEnabled(false);
		}
	}

	if (UIText* titleText = mGameOverTitle ? mGameOverTitle->GetComponent<UIText>() : nullptr)
	{
		titleText->SetEnabled(false);
	}
}

