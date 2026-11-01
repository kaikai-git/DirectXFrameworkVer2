#include "LighterItem.h"

#include "GameObject.h"
#include "LightComponent.h"
#include "MeshRenderer.h"
#include "SoundManager.h"
#include "Asset/AssetRegistry.h"
#include "AssetSelectorGUI.h"

LighterItem::LighterItem(GameObject* owner, const int& updateOrder)
	: ItemComponent(owner, updateOrder)
{
	SetItemType(ItemType::Tool);
	// モデル名をコードに埋め込まず、モデルを差し替えてもプレハブの設定変更だけで済むようにする。
	RegisterStringProperty("ClosedModelKey", "Closed Model", mClosedModelKey, PropertyFlags::Serialize);
	RegisterStringProperty("OpenModelKey", "Open Model", mOpenModelKey, PropertyFlags::Serialize);
	// 手入力による打ち間違いを防ぐため、Inspectorでは登録済みモデルの一覧から選ばせる。
	RegisterCustomProperty(PropertyFlags::Debug, [this]
		{
			const auto& models = AssetRegistry::GetInstance().GetModelMap();
			AssetSelectorGUI::Draw("Closed Model", mClosedModelKey, models);
			AssetSelectorGUI::Draw("Open Model", mOpenModelKey, models);
		});
}

LightComponent* LighterItem::FindFlameLight() const
{
    if (!mOwner) return nullptr;
    for (GameObject* child : mOwner->GetChildren())
    {
        auto* light = child ? child->GetComponent<LightComponent>() : nullptr;
        if (light) return light;
    }
    return nullptr;
}

bool LighterItem::IsLit() const
{
    const auto* light = FindFlameLight();
    return light && light->GetEnable();
}

ItemUseResult LighterItem::Use(const ItemUseContext&)
{
    auto* flameLight = FindFlameLight();
    if (!flameLight) return ItemUseResult::Failed;
    // 親の表示状態とは独立させ、所持スロットを切り替えても点火状態が残るようにする。
    const bool isOpen = flameLight->GetEnable();
    // 閉じた蓋の中から炎が出ないよう、点火・消火と同時に蓋の見た目も切り替える。
    if (auto* meshRenderer = mOwner->GetComponent<MeshRenderer>())
    {
        const std::string& modelKey = isOpen ? mClosedModelKey : mOpenModelKey;
        // モデルを設定していないプレハブでも、見た目を変えずに点火・消火だけは行えるようにする。
        if (!modelKey.empty()) meshRenderer->SetModel(modelKey, modelKey);
    }
    SoundManager::GetInstance().PlaySE(isOpen ? SE_LABEL::LIGHTER_CLOSE : SE_LABEL::LIGHTER_OPEN);
    flameLight->SetEnable(!isOpen);
    return ItemUseResult::Succeeded;
}
