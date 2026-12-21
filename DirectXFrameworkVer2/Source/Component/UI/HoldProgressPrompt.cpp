#include "HoldProgressPrompt.h"

#include "Asset/AssetRegistry.h"
#include "AssetSelectorGUI.h"
#include "Component/Player/PlayerDetector.h"
#include "GameObject.h"
#include "Image.h"
#include "Interact/IHoldProgressTarget.h"
#include "SceneManager.h"
#include "UIText.h"

HoldProgressPrompt::HoldProgressPrompt(GameObject* owner, int updateOrder)
	: Component(owner, updateOrder)
{
	RegisterGameObjectProperty("DetectorObject", "検出オブジェクト", mDetectorObject);
	RegisterGameObjectProperty("RingObject", "リングオブジェクト", mRingObject);
	RegisterGameObjectProperty("HoldTextObject", "長押しテキストオブジェクト", mHoldTextObject);
	RegisterGameObjectProperty("NameTextObject", "名前テキストオブジェクト", mNameTextObject);
	RegisterGameObjectProperty("KeyIconObject", "キーアイコンオブジェクト", mKeyIconObject);
	RegisterStringProperty("KeyboardIconKey", "キーボードアイコン", mKeyboardIconKey, PropertyFlags::Serialize);
	RegisterStringProperty("GamepadIconKey", "ゲームパッドアイコン", mGamepadIconKey, PropertyFlags::Serialize);
	RegisterCustomProperty(PropertyFlags::Debug, [this]
		{
			const std::map<std::string, std::string>& images = AssetRegistry::GetInstance().GetSpriteMap();
			AssetSelectorGUI::Draw("キーボードアイコン", mKeyboardIconKey, images);
			AssetSelectorGUI::Draw("ゲームパッドアイコン", mGamepadIconKey, images);
		});
}

void HoldProgressPrompt::StartRuntime()
{
	ResolveReferences();
	mKeyIconApplier.Reset();
	SetVisible(false);
}

void HoldProgressPrompt::UpdateRuntime()
{
	const IHoldProgressTarget* target = FindFocusedTarget();
	if (!target)
	{
		SetVisible(false);
		return;
	}

	if (mRing)
	{
		mRing->SetRadialFill(target->GetRemainingRatio());
	}
	if (mNameText)
	{
		mNameText->SetText(target->GetHoldPromptName());
	}
	// プロンプトを出している間にキーボードとゲームパッドを持ち替えても、押すべきキーの画像がすぐ追従するよう毎回確認する。
	mKeyIconApplier.Apply(mKeyIcon, mKeyboardIconKey, mGamepadIconKey);
	SetVisible(true);
}

void HoldProgressPrompt::ResolveReferences()
{
	GameObject* detectorObject = mDetectorObject.Get();
	// 指定先が消えた場合は別の検出器へ乗り換えず、未設定の場合だけプレイヤーを補う。
	if (mDetectorObject.GetUUID().empty())
	{
		if (Scene* scene = SceneManager::GetInstance().GetCurrentScene())
		{
			detectorObject = scene->FindGameObjectWithTag(Tag::Player);
		}
	}
	mPlayerDetector = detectorObject ? detectorObject->GetComponent<PlayerDetector>() : nullptr;

	GameObject* ringObject = mRingObject.Get();
	mRing = ringObject ? ringObject->GetComponent<Image>() : nullptr;
	GameObject* holdTextObject = mHoldTextObject.Get();
	mHoldText = holdTextObject ? holdTextObject->GetComponent<UIText>() : nullptr;
	GameObject* nameTextObject = mNameTextObject.Get();
	mNameText = nameTextObject ? nameTextObject->GetComponent<UIText>() : nullptr;
	GameObject* keyIconObject = mKeyIconObject.Get();
	mKeyIcon = keyIconObject ? keyIconObject->GetComponent<Image>() : nullptr;
}

const IHoldProgressTarget* HoldProgressPrompt::FindFocusedTarget() const
{
	// UI操作中や検出無効時は調査キーが効かないため、長押しを促さない。
	if (!mPlayerDetector || !mPlayerDetector->IsInteractionAvailable() || !mPlayerDetector->CanInteract())
	{
		return nullptr;
	}

	GameObject* target = mPlayerDetector->FindInteractableObject();
	if (!target)
	{
		return nullptr;
	}

	for (const std::unique_ptr<Component>& component : target->mComponents)
	{
		const IHoldProgressTarget* holdTarget = dynamic_cast<const IHoldProgressTarget*>(component.get());
		if (holdTarget && holdTarget->CanHoldProgress(mPlayerDetector->GetOwner()))
		{
			return holdTarget;
		}
	}
	return nullptr;
}

void HoldProgressPrompt::SetVisible(bool visible)
{
	mIsVisible = visible;
	if (mRing)
	{
		mRing->SetEnabled(visible);
	}
	if (mHoldText)
	{
		mHoldText->SetEnabled(visible);
	}
	if (mNameText)
	{
		mNameText->SetEnabled(visible);
	}
	if (mKeyIcon)
	{
		mKeyIcon->SetEnabled(visible);
	}
}
