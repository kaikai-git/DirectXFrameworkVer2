#pragma once
#include "ItemComponent.h"

//投げると割れる瓶のアイテム、音でNPCを引き寄せる
class BottleItem : public ItemComponent
{
public:
	HealingItem(GameObject* owner, const int& updateOrder = 20);
	ItemUseResult Use(const ItemUseContext& context) override;
	void DebugComponent() override;
	void LoadComponent(const nlohmann::json& compJson) override;
	nlohmann::json SaveComponent() override;
};

