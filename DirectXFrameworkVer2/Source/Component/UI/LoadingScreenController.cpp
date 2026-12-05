#include "LoadingScreenController.h"
#include "System/GameLoop/GameTime.h"

#include "FadeBehaviour.h"
#include "GameObject.h"
#include "Image.h"
#include "RectTransform.h"
#include "SceneManager.h"
#include "SoundManager.h"
#include "UIText.h"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <random>
#include <string>

namespace
{
	const char* const TipsFilePath = "assets/Data/LoadingTips.json";

	constexpr float PreviewLoopSeconds = 6.0f;	// 読み込み中でないときに、進捗を一周させる秒数
	constexpr float TipMaximumOpacity = 0.9f;	// 暗い背景で文字が眩しくならないよう、最も濃いときも少し抑える
}

/**
 * @brief 参照先と表示時間をInspectorとシーン保存の共通Propertyへ登録する
 * @param owner このComponentを所有するGameObject
 * @param updateOrder 更新順序
 */
LoadingScreenController::LoadingScreenController(GameObject* owner, int updateOrder)
	: Component(owner, updateOrder)
{
	RegisterGameObjectProperty("ProgressFillObject", "進捗バーオブジェクト", mProgressFillObject);
	RegisterGameObjectProperty("PercentTextObject", "パーセント表示オブジェクト", mPercentTextObject);
	RegisterGameObjectProperty("TipTextObject", "ヒントテキストオブジェクト", mTipTextObject);
	RegisterGameObjectProperty("DotObject", "ドットオブジェクト", mDotObject);
	RegisterGameObjectProperty("FadeObject", "フェードオブジェクト", mFadeObject);
	RegisterFloatProperty("BarWidth", "バー幅", mBarWidth, 1.0f, 0.0f, 10000.0f);
	RegisterFloatProperty("MinimumDisplaySeconds", "最短表示時間 (秒)", mMinimumDisplaySeconds, 0.1f, 0.0f, 60.0f);
	RegisterFloatProperty("TipIntervalSeconds", "ヒントの切り替え間隔 (秒)", mTipIntervalSeconds, 0.1f, 0.5f, 60.0f);
	RegisterFloatProperty("TipFadeSeconds", "ヒントのフェード時間 (秒)", mTipFadeSeconds, 0.01f, 0.0f, 5.0f);
	RegisterFloatProperty("FadeSeconds", "フェード時間 (秒)", mFadeSeconds, 0.01f, 0.01f, 5.0f);
	RegisterFloatProperty("ProgressFollowSpeed", "表示の追従速度 (/秒)", mProgressFollowSpeed, 0.01f, 0.01f, 10.0f);
}

void LoadingScreenController::StartRuntime()
{
	ResolveReferences();

	// 最低表示時間と暗転が終わるまで、次のシーンへ切り替えさせない。
	SceneManager::GetInstance().SetSceneLoadCompletionHeld(true);

	mTipPicker.SetTips(LoadingTipPicker::LoadFromFile(TipsFilePath), std::random_device{}());
	if (mTipText)
	{
		mTipText->SetText(mTipPicker.Next());
		mTipText->SetOpacity(0.0f);
	}
}

void LoadingScreenController::ResolveReferences()
{
	GameObject* fillObject = mProgressFillObject.Get();
	mProgressFill = fillObject ? fillObject->GetComponent<Image>() : nullptr;

	GameObject* percentTextObject = mPercentTextObject.Get();
	mPercentText = percentTextObject ? percentTextObject->GetComponent<UIText>() : nullptr;

	GameObject* tipTextObject = mTipTextObject.Get();
	mTipText = tipTextObject ? tipTextObject->GetComponent<UIText>() : nullptr;

	GameObject* dotObject = mDotObject.Get();
	mDotRect = dotObject ? dotObject->GetRectTransform() : nullptr;

	GameObject* fadeObject = mFadeObject.Get();
	mFade = fadeObject ? fadeObject->GetComponent<FadeBehaviour>() : nullptr;
}

void LoadingScreenController::UpdateRuntime()
{
	const float deltaTime = Time::GetDeltaTime();
	mElapsedSeconds += deltaTime;

	// FadeBehaviourの準備はStartRuntimeで済むが、オブジェクトの開始順は不定なので最初の更新で依頼する。
	if (!mHasStartedFadeIn)
	{
		mHasStartedFadeIn = true;
		if (mFade)
		{
			mFade->RequestFade({}, FadeType::FadeIn, mFadeSeconds);
		}
		// 前のシーンのBGMが読み込みの間ずっと流れないよう、次のシーンのBGMに備えて下げておく。
		SoundManager::GetInstance().FadeOutAllBGM(mFadeSeconds);
	}

	UpdateProgress(deltaTime);
	UpdateTip(deltaTime);
	TryFinish();
}

float LoadingScreenController::AdvanceDisplayedProgress(float displayed, float target, float maxStep)
{
	// 目標が表示より小さいときは止まるだけにして、バーを後戻りさせない。
	const float nextValue = (std::min)(displayed + (std::max)(maxStep, 0.0f), target);
	return std::clamp((std::max)(displayed, nextValue), 0.0f, 1.0f);
}

void LoadingScreenController::UpdateProgress(float deltaTime)
{
	const SceneManager& manager = SceneManager::GetInstance();
	float targetProgress = manager.GetSceneLoadProgress();
	if (!manager.IsSceneLoading())
	{
		// 読み込みの無い確認用の再生では、一周するごとに表示も先頭へ戻す。
		targetProgress = std::fmod(mElapsedSeconds / PreviewLoopSeconds, 1.0f);
		if (targetProgress < mDisplayedProgress)
		{
			mDisplayedProgress = 0.0f;
		}
	}
	mDisplayedProgress = AdvanceDisplayedProgress(mDisplayedProgress, targetProgress, mProgressFollowSpeed * deltaTime);

	const float filledWidth = mBarWidth * mDisplayedProgress;
	RectTransform* fillRect = mProgressFill ? mProgressFill->GetOwner()->GetRectTransform() : nullptr;
	if (fillRect)
	{
		fillRect->SetSize({ filledWidth, fillRect->GetSize().y });
	}

	// バーはPivotを左端にして右へ伸ばすので、左端の位置に幅を足した場所が先端になる。
	if (mDotRect && fillRect)
	{
		mDotRect->SetAnchoredPosition({ fillRect->GetAnchoredPosition().x + filledWidth, mDotRect->GetAnchoredPosition().y });
	}

	if (mPercentText)
	{
		// 文字テクスチャの再生成を抑えるため、SetTextは同じ文字列なら何もしない。整数の%にして変化を減らす。
		mPercentText->SetText(std::to_string(static_cast<int>(mDisplayedProgress * 100.0f)) + "%");
	}
}

float LoadingScreenController::CalculateTipOpacity(float elapsed, float interval, float fadeDuration)
{
	if (fadeDuration <= 0.0f)
	{
		return 1.0f;
	}
	// 表示の開始からと終了までの短い方で決めると、両端で0になり中央で1に張り付く台形になる。
	const float distanceFromEdge = (std::min)(elapsed, interval - elapsed);
	return std::clamp(distanceFromEdge / fadeDuration, 0.0f, 1.0f);
}

void LoadingScreenController::UpdateTip(float deltaTime)
{
	if (!mTipText)
	{
		return;
	}
	if (!mTipPicker.HasTips())
	{
		mTipText->SetOpacity(0.0f);
		return;
	}

	mTipElapsedSeconds += deltaTime;
	if (mTipElapsedSeconds >= mTipIntervalSeconds)
	{
		mTipElapsedSeconds = 0.0f;
		mTipText->SetText(mTipPicker.Next());
	}
	mTipText->SetOpacity(TipMaximumOpacity * CalculateTipOpacity(mTipElapsedSeconds, mTipIntervalSeconds, mTipFadeSeconds));
}

void LoadingScreenController::TryFinish()
{
	SceneManager& manager = SceneManager::GetInstance();
	// バーが100%に届く前に切り替わらないよう、表示値も条件に含める。
	if (mIsFinishing || !manager.IsSceneLoadReady() ||
		mElapsedSeconds < mMinimumDisplaySeconds || mDisplayedProgress < 1.0f)
	{
		return;
	}

	mIsFinishing = true;
	const auto allowSceneChange = []
	{
		SceneManager::GetInstance().SetSceneLoadCompletionHeld(false);
	};
	if (!mFade || !mFade->RequestFade(allowSceneChange, FadeType::FadeOut, mFadeSeconds))
	{
		// 暗転用のUIが欠けていても、ロード画面から先へ進めなくならないようにする。
		allowSceneChange();
	}
}
