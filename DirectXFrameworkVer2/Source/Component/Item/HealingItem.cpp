#include "HealingItem.h"

#include "GameObject.h"
#include "Player/PlayerHealth.h"
#include <algorithm>

/**
 * @brief 設定値と確認専用値を登録し、InspectorとJSONで定義を共有する
 * @param owner 所有するゲームオブジェクト
 * @param updateOrder 更新順序
 */
HealingItem::HealingItem(GameObject* owner, const int& updateOrder)
	: ItemComponent(owner, updateOrder)
{
	// 設定値の表示と永続化を同じ定義にまとめ、親クラスのPropertyにも追加する。
	RegisterIntProperty("HealAmount", "Heal Amount", mHealAmount, 1.0f, 1, 100);

	SetItemType(ItemType::Healing);
	GetProperties().SetPolicy("ItemType", PrefabOverridePolicy::NotOverrideable);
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

/**
 * @brief 継承Propertyを読み込んだ後も回復アイテムの種別を保証する
 * @param compJson 読込元のComponent設定
 */
void HealingItem::LoadComponent(const nlohmann::json& compJson)
{
	Component::LoadComponent(compJson);
	// 回復アイテムの種別は保存データの指定によらず固定する。
	SetItemType(ItemType::Healing);
}
