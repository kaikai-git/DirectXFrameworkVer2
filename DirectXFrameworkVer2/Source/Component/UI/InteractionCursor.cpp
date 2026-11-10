#include "InteractionCursor.h"

#include "Asset/AssetRegistry.h"
#include "AssetSelectorGUI.h"
#include "GameObject.h"
#include "Image.h"
#include "RectTransform.h"
#include "Component/Player/PlayerDetector.h"

InteractionCursor::InteractionCursor(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
}

void InteractionCursor::StartRuntime()
{
	ResolveReferences();
	// 保存されたRectTransformの大きさが設定と違っていても、開始時点の状態の大きさにそろえる。
	ApplyCursorImage(mPlayerDetector && mPlayerDetector->CanInteract(), true);
}

void InteractionCursor::UpdateRuntime(float)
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
	mRectTransform = mOwner ? mOwner->GetComponent<RectTransform>() : nullptr;

	GameObject* detectorObject = mDetectorObject.Get();
	mPlayerDetector = detectorObject ? detectorObject->GetComponent<PlayerDetector>() : nullptr;
}

void InteractionCursor::ApplyCursorImage(bool canInteract, bool force)
{
	if(!force && mShowingInteractCursor == canInteract)
	{
		return;
	}
	if (mImage)
	{
		mImage->SetImage(canInteract ? mInteractImageKey : mNormalImageKey);
	}
	// 普段は照準を邪魔しない小さな点にし、調べられるときだけ輪を大きく出して、状態が変わったことを目立たせる。
	if (mRectTransform)
	{
		const float size = canInteract ? mInteractSize : mNormalSize;
		mRectTransform->SetSize(DirectX::SimpleMath::Vector2(size, size));
	}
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
	imageChanged |= ImGui::DragFloat("Normal Size", &mNormalSize, 0.1f, 1.0f, 200.0f);
	imageChanged |= ImGui::DragFloat("Interact Size", &mInteractSize, 0.1f, 1.0f, 200.0f);
	if (imageChanged)
	{
		// 表示中の状態のままでも、変えた画像や大きさがすぐ見えるよう反映し直す。
		ApplyCursorImage(mPlayerDetector && mPlayerDetector->CanInteract(), true);
	}

	ImGui::Text("Can Interact: %s", mPlayerDetector && mPlayerDetector->CanInteract() ? "Yes" : "No");
}

void InteractionCursor::LoadComponent(const nlohmann::json& compJson)
{
	mDetectorObject.SetUUID(compJson.value("DetectorObjectUUID", std::string{}));
	mNormalImageKey = compJson.value("NormalImageKey", mNormalImageKey);
	mInteractImageKey = compJson.value("InteractImageKey", mInteractImageKey);
	mNormalSize = compJson.value("NormalSize", mNormalSize);
	mInteractSize = compJson.value("InteractSize", mInteractSize);
}

nlohmann::json InteractionCursor::SaveComponent()
{
	return
	{
		{ "DetectorObjectUUID", mDetectorObject.GetUUID() },
		{ "NormalImageKey", mNormalImageKey },
		{ "InteractImageKey", mInteractImageKey },
		{ "NormalSize", mNormalSize },
		{ "InteractSize", mInteractSize }
	};
}
