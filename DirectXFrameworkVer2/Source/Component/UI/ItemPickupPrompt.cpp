#include "ItemPickupPrompt.h"

#include "Asset/AssetRegistry.h"
#include "AssetSelectorGUI.h"
#include "Component/Item/ItemComponent.h"
#include "Component/Player/PlayerDetector.h"
#include "GameObject.h"
#include "Image.h"
#include "InputAction.h"
#include "SceneManager.h"
#include "UIText.h"

ItemPickupPrompt::ItemPickupPrompt(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
	RegisterGameObjectProperty("DetectorObject", "Detector Object", mDetectorObject);
	RegisterGameObjectProperty("KeyIconObject", "Key Icon Object", mKeyIconObject);
	RegisterGameObjectProperty("NameTextObject", "Name Text Object", mNameTextObject);
	RegisterGameObjectProperty("BackgroundObject", "Background Object", mBackgroundObject);
	RegisterGameObjectProperty("MarkerObject", "Marker Object", mMarkerObject);
	RegisterStringProperty("KeyboardIconKey", "Keyboard Icon", mKeyboardIconKey, PropertyFlags::Serialize);
	RegisterStringProperty("GamepadIconKey", "Gamepad Icon", mGamepadIconKey, PropertyFlags::Serialize);
	RegisterCustomProperty(PropertyFlags::Debug, [this]
		{
			const auto& images = AssetRegistry::GetInstance().GetSpriteMap();
			AssetSelectorGUI::Draw("Keyboard Icon", mKeyboardIconKey, images);
			AssetSelectorGUI::Draw("Gamepad Icon", mGamepadIconKey, images);
		});
}

void ItemPickupPrompt::StartRuntime()
{
	ResolveReferences();
	mHasAppliedIcon = false;
	SetVisible(false);
}

void ItemPickupPrompt::UpdateRuntime(float)
{
	ResolveReferences();
	ItemComponent* item = FindFocusedItem();
	if (!item)
	{
		SetVisible(false);
		return;
	}

	if (mNameText)
	{
		mNameText->SetText(item->GetDisplayName());
	}
	ApplyKeyIcon();
	SetVisible(true);
}

void ItemPickupPrompt::ResolveReferences()
{
	GameObject* detectorObject = mDetectorObject.Get();
	// 指定先が消えた場合は別の検出器へ乗り換えず、未設定の場合だけプレイヤーを補う。
	if (mDetectorObject.GetUUID().empty())
	{
		if (Scene* scene = SceneManager::GetInstance().GetCurrentScene())
		{
			detectorObject = scene->FindGameObjectWithTag(Tag::PLAYER);
		}
	}
	mPlayerDetector = detectorObject ? detectorObject->GetComponent<PlayerDetector>() : nullptr;

	GameObject* keyObject = mKeyIconObject.Get();
	Image* keyIcon = keyObject ? keyObject->GetComponent<Image>() : nullptr;
	// 旧ポインタは参照せず、表示先の差し替え時には同じ画像キーでも新しい部品へ適用する。
	if (keyIcon != mKeyIcon)
	{
		mHasAppliedIcon = false;
	}
	mKeyIcon = keyIcon;
	GameObject* nameObject = mNameTextObject.Get();
	mNameText = nameObject ? nameObject->GetComponent<UIText>() : nullptr;
	GameObject* backgroundObject = mBackgroundObject.Get();
	mBackground = backgroundObject ? backgroundObject->GetComponent<Image>() : nullptr;
	GameObject* markerObject = mMarkerObject.Get();
	mMarker = markerObject ? markerObject->GetComponent<Image>() : nullptr;
}

ItemComponent* ItemPickupPrompt::FindFocusedItem() const
{
	// UI操作中や検出無効時は、実際には使えない取得キーを表示しない。
	if (!mPlayerDetector || !mPlayerDetector->GetEnable() || !mPlayerDetector->GetOwner()->GetActive() ||
		InputAction::GetCurrentActionMap() != PLAYER || !mPlayerDetector->CanInteract())
	{
		return nullptr;
	}

	GameObject* target = mPlayerDetector->FindInteractableObject();
	ItemComponent* item = target ? target->GetComponent<ItemComponent>() : nullptr;
	// OnInteractedはEnableを条件にしないため、表示側でも無効なアイテムを除外しない。
	return item && !item->IsInInventory() ? item : nullptr;
}

void ItemPickupPrompt::SetVisible(bool visible)
{
	if (mKeyIcon)
	{
		mKeyIcon->SetEnable(visible);
	}
	if (mNameText)
	{
		mNameText->SetEnable(visible);
	}
	if (mBackground)
	{
		mBackground->SetEnable(visible);
	}
	if (mMarker)
	{
		mMarker->SetEnable(visible);
	}
}

void ItemPickupPrompt::ApplyKeyIcon()
{
	if (!mKeyIcon)
	{
		return;
	}
	const DeviceType device = InputSystem::GetActiveDevice();
	const std::string& key = device == GAME_PAD ? mGamepadIconKey : mKeyboardIconKey;
	if (mHasAppliedIcon && mAppliedDevice == device && mAppliedIconKey == key)
	{
		return;
	}
	mKeyIcon->SetImage(key);
	mAppliedDevice = device;
	mAppliedIconKey = key;
	mHasAppliedIcon = true;
}
