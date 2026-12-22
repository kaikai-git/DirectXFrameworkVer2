#pragma once

#include "ItemTypes.h"

class ItemComponent;

//鍵や工具などを使用できるワールドオブジェクト側に実装するインターフェース
class IItemUseTarget
{
public:
	virtual ~IItemUseTarget() = default;

	//指定されたアイテムを受け取り、使用できたかを返す
	virtual ItemUseResult OnItemUsed(ItemComponent& item, const ItemUseContext& context) = 0;
};
