#include "MoveTutorialTrigger.h"

#include "Asset/AssetRegistry.h"
#include "AssetSelectorGUI.h"
#include "Component/GameFlow/WakeUpCutscene.h"
#include "Component/UI/ActionHintBanner.h"
#include "GameObject.h"

MoveTutorialTrigger::MoveTutorialTrigger(GameObject* owner, int updateOrder)
	: Component(owner, updateOrder)
{
	mWalkHint.label = reinterpret_cast<const char*>(u8"歩く");
	mWalkHint.keyboardIconKey = "prompt_key_wasd";
	mWalkHint.gamepadIconKey = "prompt_pad_ls";
	mDashHint.label = reinterpret_cast<const char*>(u8"走る");
	mDashHint.keyboardIconKey = "prompt_key_shift";
	mDashHint.gamepadIconKey = "prompt_pad_l3";
	RegisterGameObjectProperty("CutsceneObject", "Cutscene Object", mCutsceneObject);
	RegisterGameObjectProperty("WalkBannerObject", "Walk Banner Object", mWalkHint.bannerObject);
	RegisterGameObjectProperty("DashBannerObject", "Dash Banner Object", mDashHint.bannerObject);
	RegisterFloatProperty("DisplayTime", "Display Time", mDisplayTime, 0.1f, 0.1f, 120.0f);
	RegisterStringProperty("WalkLabel", "Walk Label", mWalkHint.label);
	RegisterStringProperty("DashLabel", "Dash Label", mDashHint.label);
	RegisterStringProperty("WalkKeyboardIconKey", "Walk Keyboard Icon", mWalkHint.keyboardIconKey, PropertyFlags::Serialize);
	RegisterStringProperty("WalkGamepadIconKey", "Walk Gamepad Icon", mWalkHint.gamepadIconKey, PropertyFlags::Serialize);
	RegisterStringProperty("DashKeyboardIconKey", "Dash Keyboard Icon", mDashHint.keyboardIconKey, PropertyFlags::Serialize);
	RegisterStringProperty("DashGamepadIconKey", "Dash Gamepad Icon", mDashHint.gamepadIconKey, PropertyFlags::Serialize);
	RegisterCustomProperty(PropertyFlags::Debug, [this]
		{
			const auto& images = AssetRegistry::GetInstance().GetSpriteMap();
			AssetSelectorGUI::Draw("Walk Keyboard Icon", mWalkHint.keyboardIconKey, images);
			AssetSelectorGUI::Draw("Walk Gamepad Icon", mWalkHint.gamepadIconKey, images);
			AssetSelectorGUI::Draw("Dash Keyboard Icon", mDashHint.keyboardIconKey, images);
			AssetSelectorGUI::Draw("Dash Gamepad Icon", mDashHint.gamepadIconKey, images);
		});
}

void MoveTutorialTrigger::StartRuntime()
{
	ResolveReferences();
	ChangeState(TutorialState::WaitingForControl);
}

void MoveTutorialTrigger::UpdateRuntime(float deltaTime)
{
	mStateElapsedTime += deltaTime;

	switch (mState)
	{
	case TutorialState::WaitingForControl:
		// 起床演出と独白の間は案内したキーを押しても動けないため、操作が返るまで出さない。
		if (mCutscene && mCutscene->IsControlLocked())
		{
			break;
		}
		// 歩きと走りはどちらも最初から必要な操作なので、順番に出さず同じフレームで両方を表示する。
		mWalkHint.Show();
		mDashHint.Show();
		ChangeState(TutorialState::Showing);
		break;

	case TutorialState::Showing:
		// 操作したかどうかでは消さず、時間だけで両方を同時に消す。
		// 片方だけが先に消えると、残った案内だけが必要な操作のように見えてしまうため。
		if (mStateElapsedTime < mDisplayTime)
		{
			break;
		}
		mWalkHint.Hide();
		mDashHint.Hide();
		ChangeState(TutorialState::Finished);
		break;

	default:
		break;
	}
}

void MoveTutorialTrigger::ResolveReferences()
{
	GameObject* cutsceneObject = mCutsceneObject.Get();
	mCutscene = cutsceneObject ? cutsceneObject->GetComponent<WakeUpCutscene>() : nullptr;

	mWalkHint.ResolveBanner();
	mDashHint.ResolveBanner();
}

void MoveTutorialTrigger::ChangeState(TutorialState state)
{
	mState = state;
	mStateElapsedTime = 0.0f;
}
