#include "LighterItem.h"

#include "GameObject.h"
#include "LightComponent.h"
#include "SoundManager.h"

LighterItem::LighterItem(GameObject* owner, const int& updateOrder)
	: ItemComponent(owner, updateOrder)
{
	SetItemType(ItemType::Tool);
}

ItemUseResult LighterItem::Use(const ItemUseContext&)
{
	if (!mOwner)
	{
		return ItemUseResult::Failed;
	}

	for (GameObject* child : mOwner->GetChildren())
	{
		LightComponent* flameLight = child ? child->GetComponent<LightComponent>() : nullptr;
		if (!flameLight)
		{
			continue;
		}

		// 親の表示状態とは独立させ、所持スロットを切り替えても点火状態が残るようにする。
		const bool isOpen = flameLight->GetEnable();


		if (isOpen)
		{
			SoundManager::GetInstance().PlaySE(SE_LABEL::LIGHTER_CLOSE);
		}
		else
		{
			SoundManager::GetInstance().PlaySE(SE_LABEL::LIGHTER_OPEN);
		}
		


		flameLight->SetEnable(!isOpen);
		
		return ItemUseResult::Succeeded;
	}

	return ItemUseResult::Failed;
}
