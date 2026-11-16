#include "ActionHintBanner.h"

#include "GameObject.h"
#include "Image.h"
#include "InputAction.h"
#include "UIText.h"
#include <algorithm>

namespace
{
	constexpr float MinFadeDuration = 0.01f;	//0秒での除算を避けるための、フェード時間の下限
}

ActionHintBanner::ActionHintBanner(GameObject* owner, int updateOrder)
	: Component(owner, updateOrder)
{
	RegisterGameObjectProperty("BackgroundObject", "Background Object", mBackgroundObject);
	RegisterGameObjectProperty("KeyIconObject", "Key Icon Object", mKeyIconObject);
	RegisterGameObjectProperty("LabelTextObject", "Label Text Object", mLabelTextObject);
	RegisterFloatProperty("FadeInDuration", "Fade In Duration", mFadeInDuration, 0.01f, MinFadeDuration, 10.0f);
	RegisterFloatProperty("FadeOutDuration", "Fade Out Duration", mFadeOutDuration, 0.01f, MinFadeDuration, 10.0f);
	RegisterEnumProperty("VisibleActionMap", "Visible Action Map", mVisibleActionMap,
		ActionMapNames, static_cast<std::size_t>(ActionMap::Count));
}

void ActionHintBanner::StartRuntime()
{
	ResolveReferences();
	mState = BannerState::Hidden;
	mOpacity = 0.0f;
	mKeyIconApplier.Reset();
	ApplyOpacity(0.0f);
}

void ActionHintBanner::UpdateRuntime(float deltaTime)
{
	UpdateFade(deltaTime);
	if (mState == BannerState::Hidden)
	{
		ApplyOpacity(0.0f);
		return;
	}

	mKeyIconApplier.Apply(mKeyIcon, mKeyboardIconKey, mGamepadIconKey);
	// 案内しているキーが反応しない操作の割り当て中は、見た目だけ隠す。
	// 状態とフェードはそのまま進め、案内する割り当てへ戻った時に案内の続きを出せるようにする。
	if (InputAction::GetCurrentActionMap() == mVisibleActionMap)
	{
		ApplyOpacity(mOpacity);
	}
	else
	{
		ApplyOpacity(0.0f);
	}
}

void ActionHintBanner::Show(const std::string& label, const std::string& keyboardIconKey, const std::string& gamepadIconKey)
{
	if (mLabelText)
	{
		mLabelText->SetText(label);
	}
	mKeyboardIconKey = keyboardIconKey;
	mGamepadIconKey = gamepadIconKey;

	// 表示しきっている場合は内容の差し替えだけでよい。
	// フェードアウト中に出し直す場合も、不透明度を0へ戻さず今の濃さから戻すことで、一瞬消えたように見せない。
	if (mState != BannerState::Shown)
	{
		mState = BannerState::FadingIn;
	}
}

void ActionHintBanner::Hide()
{
	if (mState == BannerState::Hidden)
	{
		return;
	}
	mState = BannerState::FadingOut;
}

void ActionHintBanner::UpdateFade(float deltaTime)
{
	// 経過時間ではなく不透明度そのものを一定の速さで増減させることで、
	// フェードの途中でShow・Hideが切り替わっても、今の濃さから途切れずに反対向きへ進められる。
	switch (mState)
	{
	case BannerState::FadingIn:
		mOpacity += deltaTime / (std::max)(mFadeInDuration, MinFadeDuration);
		if (mOpacity >= 1.0f)
		{
			mOpacity = 1.0f;
			mState = BannerState::Shown;
		}
		break;

	case BannerState::FadingOut:
		mOpacity -= deltaTime / (std::max)(mFadeOutDuration, MinFadeDuration);
		if (mOpacity <= 0.0f)
		{
			mOpacity = 0.0f;
			mState = BannerState::Hidden;
		}
		break;

	default:
		break;
	}
}

void ActionHintBanner::ResolveReferences()
{
	GameObject* backgroundObject = mBackgroundObject.Get();
	mBackground = backgroundObject ? backgroundObject->GetComponent<Image>() : nullptr;
	GameObject* keyIconObject = mKeyIconObject.Get();
	mKeyIcon = keyIconObject ? keyIconObject->GetComponent<Image>() : nullptr;
	GameObject* labelTextObject = mLabelTextObject.Get();
	mLabelText = labelTextObject ? labelTextObject->GetComponent<UIText>() : nullptr;

	// フェードで色を書き換える前に、シーンで設定した色を基準として残す。
	// Play終了時にはシーンが保存時の状態へ戻るため、次のPlayでも元の色から取り直せる。
	if (mBackground)
	{
		mBackgroundBaseColor = mBackground->GetColor();
	}
	if (mKeyIcon)
	{
		mKeyIconBaseColor = mKeyIcon->GetColor();
	}
}

void ActionHintBanner::ApplyOpacity(float opacity)
{
	// 不透明度0でも有効なままだと描画処理が走り続けるため、見えない間は部品ごと無効にする。
	const bool isVisible = opacity > 0.0f;
	if (mBackground)
	{
		mBackground->SetEnabled(isVisible);
		DirectX::SimpleMath::Color color = mBackgroundBaseColor;
		color.w *= opacity;
		mBackground->SetColor(color);
	}
	if (mKeyIcon)
	{
		mKeyIcon->SetEnabled(isVisible);
		DirectX::SimpleMath::Color color = mKeyIconBaseColor;
		color.w *= opacity;
		mKeyIcon->SetColor(color);
	}
	if (mLabelText)
	{
		mLabelText->SetEnabled(isVisible);
		mLabelText->SetOpacity(opacity);
	}
}

void ActionHint::ResolveBanner(GameObject* fallbackObject)
{
	// 指定先が消えた場合は別の帯へ乗り換えず、未設定の場合だけ代わりのオブジェクトで補う。
	GameObject* object = bannerObject.GetUUID().empty() ? fallbackObject : bannerObject.Get();
	banner = object ? object->GetComponent<ActionHintBanner>() : nullptr;
}

void ActionHint::Show() const
{
	if (banner)
	{
		banner->Show(label, keyboardIconKey, gamepadIconKey);
	}
}

void ActionHint::Hide() const
{
	if (banner)
	{
		banner->Hide();
	}
}
