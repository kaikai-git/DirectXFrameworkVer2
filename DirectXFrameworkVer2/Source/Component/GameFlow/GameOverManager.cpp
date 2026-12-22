#include "GameOverManager.h"
#include "System/GameLoop/GameTime.h"

#include "Source/Component/UI/Button.h"
#include "GameObject.h"
#include "Source/Component/UI/Image.h"
#include "InputAction.h"
#include "Player/PlayerCapture.h"
#include "SceneManager.h"
#include "SoundManager.h"
#include "Component/UI/UIText.h"
#include "Component/UI/FadeBehaviour.h"
#include "Camera/CameraAnimation.h"
#include "UI/ItemPickupMarker.h"
#include <algorithm>

/** @brief ゲームオーバーメニューのボタンの表示と操作を切り替える処理をまとめる */
namespace
{
	/**
	 * @brief ボタンの見た目を構成するImageとUITextの表示をまとめて切り替える
	 * @param buttonObject ボタンを持つGameObject
	 * @param enabled 表示する場合はtrue
	 */
	void SetButtonGraphicsEnabled(GameObject* buttonObject, bool enabled)
	{
		if (!buttonObject)
		{
			return;
		}
		if (Image* image = buttonObject->GetComponent<Image>())
		{
			image->SetEnabled(enabled);
		}
		if (UIText* text = buttonObject->GetComponent<UIText>())
		{
			text->SetEnabled(enabled);
		}
	}

	/**
	 * @brief ゲームオーバーになる前にメニューが見えたり押されたりしないよう、ボタンを隠して操作を止める
	 * @param buttonObject ボタンを持つGameObject
	 * @return GameObjectが持つButton。無い場合はnullptr
	 */
	Button* ResolveHiddenButton(GameObject* buttonObject)
	{
		if (!buttonObject)
		{
			return nullptr;
		}

		SetButtonGraphicsEnabled(buttonObject, false);

		Button* button = buttonObject->GetComponent<Button>();
		if (button)
		{
			button->SetInteractable(false);
		}
		return button;
	}

	/**
	 * @brief フェード中に再度押されないよう、ボタンの操作と表示を完全に止める
	 * @param button 無効化するButton
	 * @param buttonObject ボタンを持つGameObject
	 */
	void DisableButton(Button* button, GameObject* buttonObject)
	{
		if (!button)
		{
			return;
		}

		button->SetInteractable(false);
		button->SetSelected(false);
		button->SetEnabled(false);
		SetButtonGraphicsEnabled(buttonObject, false);
	}
}
/**
 * @brief GameOver画面の参照と調整値をPropertyへ登録する
 * @param owner このComponentを所有するGameObject
 * @param updateOrder 更新順序
 */
GameOverManager::GameOverManager(GameObject* owner, int updateOrder)
	: Component(owner, updateOrder)
{
	RegisterGameObjectProperty("PlayerObject", "プレイヤーオブジェクト",mPlayerObject);
	RegisterGameObjectProperty("FadeObject", "フェードオブジェクト", mFadeObject);
	RegisterGameObjectProperty("GameOverTitleObject", "ゲームオーバー表示オブジェクト", mGameOverTitleObject);
	RegisterGameObjectProperty("RetryButtonObject", "リトライボタンオブジェクト", mRetryButtonObject);
	RegisterGameObjectProperty("TitleButtonObject", "タイトルボタンオブジェクト", mTitleButtonObject);
	RegisterGameObjectProperty("SelectionArrowObject", "選択矢印オブジェクト", mSelectionArrowObject);
	RegisterGameObjectProperty("HudObject", "HUDオブジェクト", mHUDObject);
	RegisterFloatProperty("FadeInDuration", "暗転時間 (秒)", mFadeOutDuration, 0.05f, 0.01f, 10.0f);
	RegisterFloatProperty("TransitionFadeDuration", "切り替えフェード時間 (秒)", mTransitionFadeDuration, 0.05f, 0.01f, 10.0f);
	RegisterFloatProperty("DeathBGMFadeOutDuration", "掴まれたときのBGMフェードアウト時間 (秒)", mDeathBGMFadeOutDuration, 0.05f, 0.0f, 10.0f);
}

/**
 * @details
 * - シーンに配置した暗幕のFadeBehaviourを取得する
 * - ゲームオーバーのタイトル、ボタン、選択矢印を非表示にする
 * - プレイヤーから掴みの状態とアイテム取得マーカーを、子カメラから演出の参照を取得する
 * - リトライとタイトルへの遷移を各ボタンに登録する
 */
void GameOverManager::StartRuntime()
{
	mPhase = Phase::WaitingForCapture;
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
	mRetryButton = ResolveHiddenButton(mRetryButtonGameObject);

	mTitleButtonGameObject = mTitleButtonObject.Get();
	mTitleButton = ResolveHiddenButton(mTitleButtonGameObject);

	mButtonMenu.SetButtons({ mRetryButton, mTitleButton });
	mButtonMenu.SetSelectionArrow(mSelectionArrowObject.Get());
	// DrawUIの順番によっては最初のフレームに矢印が描かれてしまうため、メニュー表示まで隠しておく。
	mButtonMenu.HideSelectionArrow();

	if (GameObject* player = mPlayerObject.Get())
	{
		mPlayerCapture = player->GetComponent<PlayerCapture>();
		mCameraAnimation = player->GetComponentInChildren<CameraAnimation>();
		mItemPickupMarker = player->GetComponent<ItemPickupMarker>();
	}

	if (mRetryButton)
	{
		mRetryButton->AddOnClickListener([this] { BeginSceneTransition(false); });
	}
	if (mTitleButton)
	{
		mTitleButton->AddOnClickListener([this] { BeginSceneTransition(true); });
	}
}

/**
 * @details
 * - プレイヤーが掴まれるまで待ち、検知したらUI操作に切り替えてBGMのフェードアウトを始める
 * - HUDを隠し、ジャンプスケア終了後に暗転を開始する。暗転完了後はメニュー操作を受け付ける
 * - 選択が確定したら切り替え時間が過ぎるのを待ち、シーン遷移を一度だけ要求する
 */
void GameOverManager::UpdateRuntime()
{
	const float deltaTime = Time::GetDeltaTime();
	if (mPhase == Phase::WaitingForCapture)
	{
		if (!mPlayerCapture->IsCaptured())
		{
			return;
		}

		// 掴まれている間もIsCapturedはtrueのため、待機を抜けるときに一度だけBGMをフェードアウトする。
		InputAction::ChangeActionMap(ActionMap::UI);
		SoundManager::GetInstance().FadeOutAllBGM(mDeathBGMFadeOutDuration);
		mPhase = Phase::WaitingForJumpscare;
	}

	HideHUD();
	if (mPhase == Phase::WaitingForJumpscare)
	{
		if (mCameraAnimation->IsCapturePlaying()) return;

		BeginFadeOut();
		return;
	}

	if (mPhase == Phase::MenuVisible)
	{
		mButtonMenu.Update();
		return;
	}

	if (mPhase == Phase::Transitioning)
	{
		mElapsedTime += deltaTime;
		const float duration = (std::max)(mTransitionFadeDuration, 0.01f);
		const float progress = std::clamp(mElapsedTime / duration, 0.0f, 1.0f);

		if (progress >= 1.0f)
		{
			SceneManager& sceneManager = SceneManager::GetInstance();
			if (mReturnToTitle)
			{
				// タイトルは読み込むものが少なく、ロード画面を挟むと読み込みより待ち時間の方が長くなる。
				sceneManager.RequestChangeScene(SceneName::Title);
			}
			else
			{
				// リトライでは、プレイヤーが掴まれたシーンを最初からやり直す。
				sceneManager.RequestChangeSceneWithLoading(sceneManager.GetCurrentSceneName());
			}
			mPhase = Phase::TransitionRequested;
		}
	}
}


void GameOverManager::DrawUI(Renderer*)
{
	// メニューを出す前と、項目を決定してシーンを切り替えている間は、矢印だけが残らないよう隠す。
	if (mPhase != Phase::MenuVisible)
	{
		mButtonMenu.HideSelectionArrow();
		return;
	}
	mButtonMenu.UpdateSelectionArrow();
}

/**
 * @details
 * - 暗転を毎フレーム要求しないよう、フェードの完了を待つ状態に移る
 * - 暗転が完了したらメニューを表示する。暗幕を使用できない場合はすぐに表示する
 */
void GameOverManager::BeginFadeOut()
{
	mPhase = Phase::FadingOut;
	if (!mFadeBehaviour || !mFadeBehaviour->IsEnabled() || !mFadeBehaviour->GetOwner()->IsActive() ||
		!mFadeBehaviour->RequestFade([this] { ShowMenu(); }, FadeType::FadeOut, mFadeOutDuration))
	{
		ShowMenu();
	}
}

void GameOverManager::HideHUD()
{
	if (GameObject* hud = mHUDObject.Get(); hud && hud->IsActive())
	{
		hud->SetActive(false);
	}
	// 取得マーカーはワールド空間のUIとしてHUDとは別に描かれるため、HUDを隠しても残ってしまう。
	if (mItemPickupMarker && mItemPickupMarker->IsEnabled())
	{
		mItemPickupMarker->SetEnabled(false);
	}
}

/**
 * @details
 * - ゲームオーバーのタイトルとボタンを表示し、ボタン操作を有効にする
 * - リトライを初期選択にしてメニュー操作を開始する
 */
void GameOverManager::ShowMenu()
{
	if (UIText* titleText = mGameOverTitle ? mGameOverTitle->GetComponent<UIText>() : nullptr)
	{
		titleText->SetEnabled(true);
	}

	if (mRetryButton)
	{
		SetButtonGraphicsEnabled(mRetryButtonGameObject, true);
		mRetryButton->SetInteractable(true);
	}

	if (mTitleButton)
	{
		SetButtonGraphicsEnabled(mTitleButtonGameObject, true);
		mTitleButton->SetInteractable(true);
	}

	mButtonMenu.Select(0);
	mPhase = Phase::MenuVisible;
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

	DisableButton(mRetryButton, mRetryButtonGameObject);
	DisableButton(mTitleButton, mTitleButtonGameObject);

	if (UIText* titleText = mGameOverTitle ? mGameOverTitle->GetComponent<UIText>() : nullptr)
	{
		titleText->SetEnabled(false);
	}
}

