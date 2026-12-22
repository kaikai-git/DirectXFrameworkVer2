#include "CrouchTutorialTrigger.h"
#include "System/GameLoop/GameTime.h"

#include "Asset/AssetRegistry.h"
#include "AssetSelectorGUI.h"
#include "Component/Environment/VentCoverBehaviour.h"
#include "Component/Player/PlayerMover.h"
#include "Component/UI/ActionHintBanner.h"
#include "GameObject.h"
#include "SceneManager.h"

CrouchTutorialTrigger::CrouchTutorialTrigger(GameObject* owner, int updateOrder)
	: Component(owner, updateOrder)
{
	mHint.label = "しゃがむ";
	mHint.keyboardIconKey = "prompt_key_c";
	mHint.gamepadIconKey = "prompt_pad_r3";

	RegisterGameObjectProperty("VentCoverObject", "通気口のカバーのオブジェクト", mVentCoverObject);
	RegisterGameObjectProperty("PlayerObject", "プレイヤーオブジェクト", mPlayerObject);
	RegisterGameObjectProperty("BannerObject", "操作ガイドバナーオブジェクト", mHint.bannerObject);
	RegisterFloatProperty("ShowDelay", "表示までの待ち時間 (秒)", mShowDelay, 0.05f, 0.0f, 10.0f);
	RegisterFloatProperty("HideDelayAfterCrouch", "しゃがみ後の非表示までの時間 (秒)", mHideDelayAfterCrouch, 0.05f, 0.0f, 10.0f);
	RegisterFloatProperty("MaxDisplayTime", "最長表示時間 (秒)", mMaxDisplayTime, 0.1f, 0.1f, 120.0f);
	RegisterStringProperty("Label", "テキスト", mHint.label);
	RegisterStringProperty("KeyboardIconKey", "キーボードアイコン", mHint.keyboardIconKey, PropertyFlags::Serialize);
	RegisterStringProperty("GamepadIconKey", "ゲームパッドアイコン", mHint.gamepadIconKey, PropertyFlags::Serialize);
	RegisterCustomProperty(PropertyFlags::Debug, [this]
		{
			const std::map<std::string, std::string>& images = AssetRegistry::GetInstance().GetSpriteMap();
			AssetSelectorGUI::Draw("キーボードアイコン", mHint.keyboardIconKey, images);
			AssetSelectorGUI::Draw("ゲームパッドアイコン", mHint.gamepadIconKey, images);
		});
}

void CrouchTutorialTrigger::StartRuntime()
{
	ResolveReferences();
	ChangeState(TutorialState::WaitingForCoverRemoval);
}

void CrouchTutorialTrigger::UpdateRuntime()
{
	const float deltaTime = Time::GetDeltaTime();
	mStateElapsedTime += deltaTime;

	switch (mState)
	{
	case TutorialState::WaitingForCoverRemoval:
		// カバーが外れて初めてダクトへ入れるようになるため、外れた時点を操作ガイドの起点にする。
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
		// 待っている間にしゃがみ終えていれば、しゃがむ操作は分かっているため表示せずに終える。
		// 外れた瞬間ではなく表示直前に判定し、しゃがみかけの途中だった場合も操作ガイドを出さないようにする。
		if (IsPlayerCrouched())
		{
			ChangeState(TutorialState::Finished);
			break;
		}
		mHint.Show();
		ChangeState(TutorialState::Showing);
		break;

	case TutorialState::Showing:
		if (IsPlayerCrouched())
		{
			ChangeState(TutorialState::WaitingToHide);
			break;
		}
		// しゃがまずに別の場所へ向かった場合も、操作ガイドが画面に残り続けて視界を遮らないよう時間で打ち切る。
		if (mStateElapsedTime >= mMaxDisplayTime)
		{
			mHint.Hide();
			ChangeState(TutorialState::Finished);
		}
		break;

	case TutorialState::WaitingToHide:
		// しゃがんだ瞬間に消すと操作が通じたかが伝わりにくいため、少し表示を残してから消す。
		// 待っている間に立ち上がっても操作ガイドは役目を終えているので、再表示はしない。
		if (mStateElapsedTime >= mHideDelayAfterCrouch)
		{
			mHint.Hide();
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

	mHint.ResolveBanner(mOwner);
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
