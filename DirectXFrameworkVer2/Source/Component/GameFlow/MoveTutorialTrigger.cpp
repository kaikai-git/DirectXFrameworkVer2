#include "MoveTutorialTrigger.h"
#include "System/GameLoop/GameTime.h"

#include "Asset/AssetRegistry.h"
#include "AssetSelectorGUI.h"
#include "Component/GameFlow/WakeUpCutscene.h"
#include "Component/UI/ActionHintBanner.h"
#include "GameObject.h"

MoveTutorialTrigger::MoveTutorialTrigger(GameObject* owner, int updateOrder)
	: Component(owner, updateOrder)
{
	mWalkHint.label = "歩く";
	mWalkHint.keyboardIconKey = "prompt_key_wasd";
	mWalkHint.gamepadIconKey = "prompt_pad_ls";
	mDashHint.label = "走る";
	mDashHint.keyboardIconKey = "prompt_key_shift";
	mDashHint.gamepadIconKey = "prompt_pad_l3";
	RegisterGameObjectProperty("CutsceneObject", "カットシーンオブジェクト", mCutsceneObject);
	RegisterGameObjectProperty("WalkBannerObject", "歩く操作ガイドバナーオブジェクト", mWalkHint.bannerObject);
	RegisterGameObjectProperty("DashBannerObject", "走る操作ガイドバナーオブジェクト", mDashHint.bannerObject);
	RegisterFloatProperty("DisplayTime", "表示時間 (秒)", mDisplayTime, 0.1f, 0.1f, 120.0f);
	RegisterStringProperty("WalkLabel", "歩く操作ガイドのテキスト", mWalkHint.label);
	RegisterStringProperty("DashLabel", "走る操作ガイドのテキスト", mDashHint.label);
	RegisterStringProperty("WalkKeyboardIconKey", "歩く操作のキーボードアイコン", mWalkHint.keyboardIconKey, PropertyFlags::Serialize);
	RegisterStringProperty("WalkGamepadIconKey", "歩く操作のゲームパッドアイコン", mWalkHint.gamepadIconKey, PropertyFlags::Serialize);
	RegisterStringProperty("DashKeyboardIconKey", "走る操作のキーボードアイコン", mDashHint.keyboardIconKey, PropertyFlags::Serialize);
	RegisterStringProperty("DashGamepadIconKey", "走る操作のゲームパッドアイコン", mDashHint.gamepadIconKey, PropertyFlags::Serialize);
	RegisterCustomProperty(PropertyFlags::Debug, [this]
		{
			const std::map<std::string, std::string>& images = AssetRegistry::GetInstance().GetSpriteMap();
			AssetSelectorGUI::Draw("歩く操作のキーボードアイコン", mWalkHint.keyboardIconKey, images);
			AssetSelectorGUI::Draw("歩く操作のゲームパッドアイコン", mWalkHint.gamepadIconKey, images);
			AssetSelectorGUI::Draw("走る操作のキーボードアイコン", mDashHint.keyboardIconKey, images);
			AssetSelectorGUI::Draw("走る操作のゲームパッドアイコン", mDashHint.gamepadIconKey, images);
		});
}

void MoveTutorialTrigger::StartRuntime()
{
	ResolveReferences();
	ChangeState(TutorialState::WaitingForControl);
}

void MoveTutorialTrigger::UpdateRuntime()
{
	const float deltaTime = Time::GetDeltaTime();
	mStateElapsedTime += deltaTime;

	switch (mState)
	{
	case TutorialState::WaitingForControl:
		// 起床演出と独白の間は表示したキーを押しても動けないため、操作が返るまで出さない。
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
		// 片方だけが先に消えると、残った操作ガイドだけが必要な操作のように見えてしまうため。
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
