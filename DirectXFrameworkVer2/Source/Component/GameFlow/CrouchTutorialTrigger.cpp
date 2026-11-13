#include "CrouchTutorialTrigger.h"

#include "Asset/AssetRegistry.h"
#include "AssetSelectorGUI.h"
#include "Component/Environment/VentCoverBehaviour.h"
#include "Component/Player/PlayerMover.h"
#include "Component/UI/ActionHintBanner.h"
#include "GameObject.h"
#include "SceneManager.h"

CrouchTutorialTrigger::CrouchTutorialTrigger(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
	// プロジェクトに/utf-8指定が無く、通常の文字列リテラルはCP932になるため、UTF-8として明示する。
	mLabel = reinterpret_cast<const char*>(u8"しゃがむ");

	RegisterGameObjectProperty("VentCoverObject", "Vent Cover Object", mVentCoverObject);
	RegisterGameObjectProperty("PlayerObject", "Player Object", mPlayerObject);
	RegisterGameObjectProperty("BannerObject", "Banner Object", mBannerObject);
	RegisterFloatProperty("ShowDelay", "Show Delay", mShowDelay, 0.05f, 0.0f, 10.0f);
	RegisterFloatProperty("HideDelayAfterCrouch", "Hide Delay After Crouch", mHideDelayAfterCrouch, 0.05f, 0.0f, 10.0f);
	RegisterFloatProperty("MaxDisplayTime", "Max Display Time", mMaxDisplayTime, 0.1f, 0.1f, 120.0f);
	RegisterStringProperty("Label", "Label", mLabel);
	RegisterStringProperty("KeyboardIconKey", "Keyboard Icon", mKeyboardIconKey, PropertyFlags::Serialize);
	RegisterStringProperty("GamepadIconKey", "Gamepad Icon", mGamepadIconKey, PropertyFlags::Serialize);
	RegisterCustomProperty(PropertyFlags::Debug, [this]
		{
			const auto& images = AssetRegistry::GetInstance().GetSpriteMap();
			AssetSelectorGUI::Draw("Keyboard Icon", mKeyboardIconKey, images);
			AssetSelectorGUI::Draw("Gamepad Icon", mGamepadIconKey, images);
		});
}

void CrouchTutorialTrigger::StartRuntime()
{
	ResolveReferences();
	ChangeState(TutorialState::WaitingForCoverRemoval);
}

void CrouchTutorialTrigger::UpdateRuntime(float deltaTime)
{
	mStateElapsedTime += deltaTime;

	switch (mState)
	{
	case TutorialState::WaitingForCoverRemoval:
		// カバーが外れて初めてダクトへ入れるようになるため、外れた時点を案内の起点にする。
		// 出口側のカバーはダクトの中からしゃがんだまま外すため、監視対象には入口側だけを指定する。
		if (mVentCover && mVentCover->IsRemoved())
		{
			ChangeState(TutorialState::WaitingToShow);
		}
		break;

	case TutorialState::WaitingToShow:
		if (mStateElapsedTime < mShowDelay)
		{
			break;
		}
		// 待っている間にしゃがみ終えていれば、しゃがむ操作は分かっているため案内せずに終える。
		// 外れた瞬間ではなく表示直前に判定し、しゃがみかけの途中だった場合も案内を出さないようにする。
		if (IsPlayerCrouched())
		{
			ChangeState(TutorialState::Finished);
			break;
		}
		if (mBanner)
		{
			mBanner->Show(mLabel, mKeyboardIconKey, mGamepadIconKey);
		}
		ChangeState(TutorialState::Showing);
		break;

	case TutorialState::Showing:
		if (IsPlayerCrouched())
		{
			ChangeState(TutorialState::WaitingToHide);
			break;
		}
		// しゃがまずに別の場所へ向かった場合も、案内が画面に残り続けて視界を遮らないよう時間で打ち切る。
		if (mStateElapsedTime >= mMaxDisplayTime)
		{
			if (mBanner)
			{
				mBanner->Hide();
			}
			ChangeState(TutorialState::Finished);
		}
		break;

	case TutorialState::WaitingToHide:
		// しゃがんだ瞬間に消すと操作が通じたかが伝わりにくいため、少し表示を残してから消す。
		// 待っている間に立ち上がっても案内は役目を終えているので、再表示はしない。
		if (mStateElapsedTime >= mHideDelayAfterCrouch)
		{
			if (mBanner)
			{
				mBanner->Hide();
			}
			ChangeState(TutorialState::Finished);
		}
		break;

	default:
		break;
	}
}

void CrouchTutorialTrigger::ResolveReferences()
{
	GameObject* ventCoverObject = mVentCoverObject.Get();
	mVentCover = ventCoverObject ? ventCoverObject->GetComponent<VentCoverBehaviour>() : nullptr;

	GameObject* playerObject = mPlayerObject.Get();
	// 指定先が消えた場合は別のプレイヤーへ乗り換えず、未設定の場合だけTagで補う。
	if (mPlayerObject.GetUUID().empty())
	{
		if (Scene* scene = SceneManager::GetInstance().GetCurrentScene())
		{
			playerObject = scene->FindGameObjectWithTag(Tag::Player);
		}
	}
	mPlayerMover = playerObject ? playerObject->GetComponent<PlayerMover>() : nullptr;

	GameObject* bannerObject = mBannerObject.GetUUID().empty() ? mOwner : mBannerObject.Get();
	mBanner = bannerObject ? bannerObject->GetComponent<ActionHintBanner>() : nullptr;
}

bool CrouchTutorialTrigger::IsPlayerCrouched() const
{
	// 姿勢の進行率はしゃがみの遷移を終えた時だけ1になる。
	// 遷移途中はまだ当たり判定が縮みきっておらずダクトへ入れないため、しゃがんだとは扱わない。
	return mPlayerMover && mPlayerMover->GetCrouchAmount() >= 1.0f;
}

void CrouchTutorialTrigger::ChangeState(TutorialState state)
{
	mState = state;
	mStateElapsedTime = 0.0f;
}
