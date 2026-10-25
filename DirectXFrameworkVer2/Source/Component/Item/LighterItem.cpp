#include "LighterItem.h"

#include "GameObject.h"
#include "LightComponent.h"
#include "SoundManager.h"

LighterItem::LighterItem(GameObject* owner, const int& updateOrder)
	: ItemComponent(owner, updateOrder)
{
	SetItemType(ItemType::Tool);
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
    SoundManager::GetInstance().PlaySE(isOpen ? SE_LABEL::LIGHTER_CLOSE : SE_LABEL::LIGHTER_OPEN);
    flameLight->SetEnable(!isOpen);
    return ItemUseResult::Succeeded;
}
