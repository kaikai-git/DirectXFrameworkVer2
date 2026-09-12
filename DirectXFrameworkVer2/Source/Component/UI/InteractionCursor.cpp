#include "InteractionCursor.h"

#include "Asset/AssetRegistry.h"
#include "AssetSelectorGUI.h"
#include "GameObject.h"
#include "Image.h"
#include "PlayerDetector.h"

InteractionCursor::InteractionCursor(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
	componentName = "InteractionCursor";
}

void InteractionCursor::Start()
{
	ResolveReferences();
	ApplyCursorImage(mPlayerDetector->CanInteract());
}

void InteractionCursor::Update(float)
{
	//参照設定後に対象が生成された場合にも取得できるよう、未取得時は再解決する
	if (!mImage || !mPlayerDetector)
	{
		ResolveReferences();
	}

	ApplyCursorImage(mPlayerDetector && mPlayerDetector->CanInteract());
}

void InteractionCursor::ResolveReferences()
{
	mImage = mOwner ? mOwner->GetComponent<Image>() : nullptr;

	GameObject* detectorObject = mDetectorObject.Get();
	mPlayerDetector = detectorObject ? detectorObject->GetComponent<PlayerDetector>() : nullptr;
}

void InteractionCursor::ApplyCursorImage(bool canInteract)
{
	if(mShowingInteractCursor == canInteract)
	{
		return;
	}
	mImage->SetImage(canInteract ? mInteractImageKey : mNormalImageKey);
	mShowingInteractCursor = canInteract;
}

void InteractionCursor::DebugComponent()
{
	if (mDetectorObject.DebugGUI("Detector Object"))
	{
		ResolveReferences();
	}

	const auto& spriteAssets = AssetRegistry::GetInstance().GetSpriteMap();
	bool imageChanged = AssetSelectorGUI::Draw("Normal Image", mNormalImageKey, spriteAssets);
	imageChanged |= AssetSelectorGUI::Draw("Interact Image", mInteractImageKey, spriteAssets);
	if (imageChanged)
	{
		ApplyCursorImage( mPlayerDetector->CanInteract());
	}

	ImGui::Text("Can Interact: %s", mPlayerDetector && mPlayerDetector->CanInteract() ? "Yes" : "No");
}

void InteractionCursor::LoadComponent(const nlohmann::json& compJson)
{
	mDetectorObject.SetUUID(compJson.value("DetectorObjectUUID", std::string{}));
	mNormalImageKey = compJson.value("NormalImageKey", mNormalImageKey);
	mInteractImageKey = compJson.value("InteractImageKey", mInteractImageKey);
}

nlohmann::json InteractionCursor::SaveComponent()
{
	return
	{
		{ "Type", componentName },
		{ "DetectorObjectUUID", mDetectorObject.GetUUID() },
		{ "NormalImageKey", mNormalImageKey },
		{ "InteractImageKey", mInteractImageKey }
	};
}
