#include "GameOverManager.h"
#include "System/GameLoop/GameTime.h"

#include "Source/Component/UI/Button.h"
#include "GameObject.h"
#include "Source/Component/UI/Image.h"
#include "InputAction.h"
#include "Source/Component/Player/PlayerHealth.h"
#include "SceneManager.h"
#include "SoundManager.h"
#include "Component/UI/UIText.h"
#include "Component/UI/FadeBehaviour.h"
#include "Camera/FirstPersonCamera.h"
#include "Player/PlayerDamageVignette.h"
#include "UI/ItemPickupMarker.h"
#include <algorithm>

namespace
{
	/**
	 * @brief プレイヤーの子から、死亡時に倒れ込む一人称カメラを探す
	 *
	 * Sceneは全GameObjectの親子関係を復元してからStartRuntimeを呼ぶため、StartRuntime内で子を探せる。
	 * @param player プレイヤーのGameObject
	 * @return 見つかったFirstPersonCamera。無い場合はnullptr
	 */
	FirstPersonCamera* FindPlayerCamera(GameObject* player)
	{
		if (!player)
		{
			return nullptr;
		}
		return player->GetComponentInChildren<FirstPersonCamera>();
	}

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
	 * @brief 死亡前にメニューが見えたり押されたりしないよう、ボタンを隠して操作を止める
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
	RegisterFloatProperty("FadeInDuration", "フェードイン時間 (秒)", mFadeInDuration, 0.05f, 0.01f, 10.0f);
	RegisterFloatProperty("TransitionFadeDuration", "切り替えフェード時間 (秒)", mTransitionFadeDuration, 0.05f, 0.01f, 10.0f);
	RegisterFloatProperty("OverlayOpacity", "暗幕の不透明度", mOverlayOpacity, 0.05f, 0.0f, 1.0f);
	RegisterFloatProperty("DeathBGMFadeOutDuration", "死亡時のBGMフェードアウト時間 (秒)", mDeathBGMFadeOutDuration, 0.05f, 0.0f, 10.0f);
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
	mRetryButton = ResolveHiddenButton(mRetryButtonGameObject);

	mTitleButtonGameObject = mTitleButtonObject.Get();
	mTitleButton = ResolveHiddenButton(mTitleButtonGameObject);

	mButtonMenu.SetButtons({ mRetryButton, mTitleButton });
	mButtonMenu.SetSelectionArrow(mSelectionArrowObject.Get());
	// DrawUIの順番によっては最初のフレームに矢印が描かれてしまうため、死亡するまでは最初から隠しておく。
	mButtonMenu.HideSelectionArrow();

	GameObject* playerObject = mPlayerObject.Get();
	mPlayerHealth = playerObject ? playerObject->GetComponent<PlayerHealth>() : nullptr;
	mDamageVignette = playerObject ? playerObject->GetComponent<PlayerDamageVignette>() : nullptr;
	mDeathCamera = FindPlayerCamera(playerObject);
	mItemPickupMarker = playerObject ? playerObject->GetComponent<ItemPickupMarker>() : nullptr;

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



void GameOverManager::UpdateRuntime()
{
	const float deltaTime = Time::GetDeltaTime();
	if (mPhase == Phase::WaitingForDeath)
	{
		if (!mPlayerHealth || !mPlayerHealth->IsDead())
		{
			return;
		}

		// 死亡後はUI操作へ切り替え、ゲームプレイ中の入力でメニューが動かないようにする。
		InputAction::ChangeActionMap(ActionMap::UI);
		// 死亡と同時に曲を切ると唐突に聞こえるため、倒れ込みと赤みの広がりに合わせて徐々に下げてから止める。
		// 死亡の検知は一度だけ通るため、フェードの要求が毎フレーム重なることはない。
		SoundManager::GetInstance().FadeOutAllBGM(mDeathBGMFadeOutDuration);
		mPhase = Phase::WaitingForDeathCamera;
	}

	// 照準や取得表示は倒れ込みや赤い画面、ゲームオーバーのメニューの上に残ると邪魔になるため、死亡後は隠し続ける。
	HideHUD();

	if (mPhase == Phase::WaitingForDeathCamera)
	{
		// 倒れ込みはPlayerHealthが死亡と同時に要求するため、この時点で再生中になっている。
		// 床に倒れきってから赤みを広げ、倒れる動きと画面が赤く染まる動きを順番に見せる。
		if (mDeathCamera && mDeathCamera->IsDeathCameraPlaying())
		{
			return;
		}

		// 無効なComponentは更新されず広がりが進まないため、待ち続けないよう段階ごと飛ばす。
		if (mDamageVignette && mDamageVignette->IsEnabled())
		{
			mDamageVignette->BeginDeathSpread();
			mPhase = Phase::SpreadingDeathVignette;
		}
		else
		{
			BeginFadeIn();
		}
	}

	if (mPhase == Phase::SpreadingDeathVignette)
	{
		// 赤みが画面中央まで広がりきってから、メニューを出す段階へ進める。
		if (mDamageVignette && mDamageVignette->IsEnabled() && !mDamageVignette->IsDeathSpreadFinished())
		{
			return;
		}
		BeginFadeIn();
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
		mButtonMenu.Update();
		return;
	}

	if (mPhase == Phase::Transitioning)
	{
		mElapsedTime += (std::max)(deltaTime, 0.0f);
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
				// リトライは死亡したシーンを作り直し、削除済みの固定テストシーンへ遷移しない。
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
 * @brief 死亡時の演出が終わった後、メニューを表示するまでの待ち時間を始める
 */
void GameOverManager::BeginFadeIn()
{
	mPhase = Phase::FadingIn;
	mElapsedTime = 0.0f;
	mFadeStartAlpha = 0.0f;
	mFadeTargetAlpha = std::clamp(mOverlayOpacity, 0.0f, 1.0f);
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
		SetButtonGraphicsEnabled(mRetryButtonGameObject, true);
		mRetryButton->SetInteractable(true);
	}

	if (mTitleButton)
	{
		SetButtonGraphicsEnabled(mTitleButtonGameObject, true);
		mTitleButton->SetInteractable(true);
	}

	mButtonMenu.Select(0);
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

	DisableButton(mRetryButton, mRetryButtonGameObject);
	DisableButton(mTitleButton, mTitleButtonGameObject);

	if (UIText* titleText = mGameOverTitle ? mGameOverTitle->GetComponent<UIText>() : nullptr)
	{
		titleText->SetEnabled(false);
	}
}

