#include "HoldProgressPrompt.h"

#include "Asset/AssetRegistry.h"
#include "AssetSelectorGUI.h"
#include "Component/Player/PlayerDetector.h"
#include "GameObject.h"
#include "Image.h"
#include "Interact/IHoldProgressTarget.h"
#include "SceneManager.h"
#include "UIText.h"

HoldProgressPrompt::HoldProgressPrompt(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
	RegisterGameObjectProperty("DetectorObject", "Detector Object", mDetectorObject);
	RegisterGameObjectProperty("RingObject", "Ring Object", mRingObject);
	RegisterGameObjectProperty("HoldTextObject", "Hold Text Object", mHoldTextObject);
	RegisterGameObjectProperty("NameTextObject", "Name Text Object", mNameTextObject);
	RegisterGameObjectProperty("KeyIconObject", "Key Icon Object", mKeyIconObject);
	RegisterStringProperty("KeyboardIconKey", "Keyboard Icon", mKeyboardIconKey, PropertyFlags::Serialize);
	RegisterStringProperty("GamepadIconKey", "Gamepad Icon", mGamepadIconKey, PropertyFlags::Serialize);
	RegisterCustomProperty(PropertyFlags::Debug, [this]
		{
			const auto& images = AssetRegistry::GetInstance().GetSpriteMap();
			AssetSelectorGUI::Draw("Keyboard Icon", mKeyboardIconKey, images);
			AssetSelectorGUI::Draw("Gamepad Icon", mGamepadIconKey, images);
		});
}

void HoldProgressPrompt::StartRuntime()
{
	ResolveReferences();
	mKeyIconApplier.Reset();
	SetVisible(false);
}

void HoldProgressPrompt::UpdateRuntime(float)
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
	// 案内を出している間にキーボードとゲームパッドを持ち替えても、押すべきキーの画像がすぐ追従するよう毎回確認する。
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

	for (const auto& component : target->mComponents)
	{
		const auto* holdTarget = dynamic_cast<const IHoldProgressTarget*>(component.get());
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
