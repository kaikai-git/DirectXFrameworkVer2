#include "HealingItem.h"

#include "GameObject.h"
#include "Player/PlayerHealth.h"
#include <algorithm>

HealingItem::HealingItem(GameObject* owner, const int& updateOrder)
	: ItemComponent(owner, updateOrder)
{
	componentName = "HealingItem";
	SetItemType(ItemType::Healing);
}

ItemUseResult HealingItem::Use(const ItemUseContext& context)
{
	//使用者自身のPlayerHealthを取得して回復するため、調べている対象は必要としない
	PlayerHealth* playerHealth = context.user ? context.user->GetComponent<PlayerHealth>() : nullptr;
	if (!playerHealth || !playerHealth->Heal(mHealAmount))
	{
		return ItemUseResult::Failed;
	}
	//回復に成功した場合だけ、インベントリからアイテムを消費する
	return ItemUseResult::Consumed;
}

void HealingItem::DebugComponent()
{
	ItemComponent::DebugComponent();
	ImGui::DragInt("Heal Amount", &mHealAmount, 1, 1, 100);
}

void HealingItem::LoadComponent(const nlohmann::json& compJson)
{
	ItemComponent::LoadComponent(compJson);
	SetItemType(ItemType::Healing);
	mHealAmount = (std::max)(compJson.value("HealAmount", mHealAmount), 1);
}

nlohmann::json HealingItem::SaveComponent()
{
	nlohmann::json compJson = ItemComponent::SaveComponent();
	compJson["Type"] = componentName;
	compJson["HealAmount"] = mHealAmount;
	return compJson;
}
