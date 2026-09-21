#pragma once

#include "ItemComponent.h"

//使用者の体力を回復し、使用後に消費されるアイテム
class HealingItem : public ItemComponent
{
	DECLARE_COMPONENT(HealingItem)

private:
	int mHealAmount = 1; //一度の使用で回復する体力

public:
	HealingItem(GameObject* owner, const int& updateOrder = 20);
	ItemUseResult Use(const ItemUseContext& context) override;
	void DebugComponent() override;
	void LoadComponent(const nlohmann::json& compJson) override;
	nlohmann::json SaveComponent() override;
};
