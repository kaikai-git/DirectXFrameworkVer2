#include "PauseMenu.h"

#include "Button.h"
#include "FadeBehaviour.h"
#include "GameObject.h"
#include "InputAction.h"
#include "SceneManager.h"
#include "SoundEventSystem.h"
#include "SoundManager.h"
#include "System/GameLoop/GameTime.h"

namespace
{
	// 決定音が鳴り終わるよう、既存のタイトル遷移と同じ長さで暗転する。
	constexpr float TitleFadeDurationSeconds = 1.5f;
}

/**
 * @brief ポーズ画面の各UI要素をシーン上で差し替えられるように参照を登録する
 * @param owner このComponentを所有するGameObject
 * @param updateOrder 更新順序
 */
PauseMenu::PauseMenu(GameObject* owner, int updateOrder)
	: Component(owner, updateOrder)
{
	RegisterGameObjectProperty("PanelObject", "ポーズパネル", mPanelObject);
	RegisterGameObjectProperty("ResumeButtonObject", "続きからボタン", mResumeButtonObject);
	RegisterGameObjectProperty("TitleButtonObject", "タイトルに戻るボタン", mTitleButtonObject);
	RegisterGameObjectProperty("FadeOverlayObject", "暗転用の幕", mFadeOverlayObject);
	RegisterGameObjectProperty("SelectionArrowObject", "選択矢印", mSelectionArrowObject);
}

/** @brief EditorのStopなどで抜けた場合も、次のシーンにポーズ状態を持ち越さない */
PauseMenu::~PauseMenu()
{
	if (mState != State::Closed)
	{
		Time::SetGamePaused(false);
		SoundManager::GetInstance().ResumeGameAudio();
	}
}

/** @brief 非表示のパネルも参照できる開始時に、ゲーム停止中に操作するボタンを設定する */
void PauseMenu::StartRuntime()
{
	mPanel = mPanelObject.Get();
	GameObject* resumeObject = mResumeButtonObject.Get();
	GameObject* titleObject = mTitleButtonObject.Get();
	GameObject* fadeObject = mFadeOverlayObject.Get();
	mResumeButton = resumeObject ? resumeObject->GetComponent<Button>() : nullptr;
	mTitleButton = titleObject ? titleObject->GetComponent<Button>() : nullptr;
	mFade = fadeObject ? fadeObject->GetComponent<FadeBehaviour>() : nullptr;
	if (!mPanel || !mResumeButton || !mTitleButton || !mFade) return;

	mResumeButton->SetUseUnscaledTime(true);
	mTitleButton->SetUseUnscaledTime(true);
	mResumeButton->AddOnClickListener([this] { Resume(); });
	mTitleButton->AddOnClickListener([this] { BeginTitleTransition(); });
	mButtonMenu.SetButtons({ mResumeButton, mTitleButton });
	mButtonMenu.SetSelectionArrow(mSelectionArrowObject.Get());
}

/** @brief 開閉と上下入力を扱い、暗転を選んだ後は完了通知を待つ */
void PauseMenu::UpdateUnscaled()
{
	if (mState == State::Closed)
	{
		if (InputAction::Triggered(Action::OpenPause)) Open();
		// 入力マップを切り替えたフレームで、同じTabやマイナスを閉じる操作として拾わない。
		return;
	}

	if (mState == State::FadingToTitle)
	{
		return;
	}

	// 開く操作と同じフレームのクリックや決定を拾わないよう、次の更新でボタンを有効にする。
	if (mState == State::Opening)
	{
		mResumeButton->SetInteractable(true);
		mTitleButton->SetInteractable(true);
		mState = State::Open;
	}

	if (InputAction::Triggered(Action::ClosePause))
	{
		SoundManager::GetInstance().PlaySE(SELabel::Cancel);
		Resume();
		return;
	}

	const bool resumeWasSelected = mResumeButton->IsSelected();
	mButtonMenu.Update();
	if (resumeWasSelected != mResumeButton->IsSelected())
	{
		SoundManager::GetInstance().PlaySE(SELabel::Select);
	}
}

/** @brief 全Buttonの更新後に、マウス操作も反映された選択位置へ矢印を描く */
void PauseMenu::DrawUI(Renderer*)
{
	if (mState == State::Opening || mState == State::Open)
	{
		mButtonMenu.UpdateSelectionArrow();
	}
}

/** @brief UIの参照を確認してから、時間と再生中のゲーム音を停止してメニューを開く */
void PauseMenu::Open()
{
	if (!mPanel || !mResumeButton || !mTitleButton || !mFade) return;
	if (!SoundManager::GetInstance().PauseGameAudio()) return;

	mPanel->SetActive(true);
	Time::SetGamePaused(true);
	InputAction::ChangeActionMap(ActionMap::UI);
	mResumeButton->SetInteractable(false);
	mTitleButton->SetInteractable(false);
	// 開く前から押していた上下入力を記録し、いったん離すまで初期選択を維持する。
	mButtonMenu.Update();
	mButtonMenu.Select(0);
	mState = State::Opening;
}

/** @brief 音を続きから再生し、操作先をフレーム末尾で戻してから次のフレームでゲームを再開する */
void PauseMenu::Resume()
{
	if (!SoundManager::GetInstance().ResumeGameAudio()) return;

	mResumeButton->SetInteractable(false);
	mTitleButton->SetInteractable(false);
	mPanel->SetActive(false);
	InputAction::RequestActionMapChange(ActionMap::Player);
	Time::RequestGameResume();
	mState = State::Closed;
}

/** @brief 決定後はメニュー操作を止め、ゲームを一時停止したまま暗転を始める */
void PauseMenu::BeginTitleTransition()
{
	if (!mFade->IsEnabled()) return;
	if (!mFade->RequestFade([this] { FinishTitleTransition(); }, FadeType::FadeOut, TitleFadeDurationSeconds)) return;

	mResumeButton->SetInteractable(false);
	mTitleButton->SetInteractable(false);
	mButtonMenu.HideSelectionArrow();
	mState = State::FadingToTitle;
}

/** @brief 暗転が終わってから音を片付け、描画後にロード画面へ切り替える */
void PauseMenu::FinishTitleTransition()
{
	// 今のフレームでは暗転した画面を描き、次のフレームからロード画面を更新する。
	Time::SetTimeScale(1.0f);
	Time::RequestGameResume();
	mState = State::Closed;
	SoundEventSystem::GetInstance().Clear();
	SoundManager::GetInstance().StopAll();
	SceneManager::GetInstance().RequestChangeSceneWithLoading(SceneName::Title);
}
