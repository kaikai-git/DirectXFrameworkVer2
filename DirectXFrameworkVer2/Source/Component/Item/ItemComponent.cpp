#include "ItemComponent.h"

#include "IItemUseTarget.h"
#include "PlayerInventory.h"
#include "Collider.h"
#include "GameObject.h"
#include "SceneManager.h"
#include "Transform.h"
#include <iostream>

ItemComponent::ItemComponent(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
	RegisterStringProperty("ItemId", "Item Id", mItemId);
	RegisterStringProperty("DisplayName", "Display Name", mDisplayName);
	RegisterStringProperty("Description", "Description", mDescription);
	RegisterEnumProperty(
		"ItemType",
		"Item Type",
		mItemType,
		ITEM_TYPE_NAMES,
		static_cast<std::size_t>(ItemType::Count));
	RegisterBoolProperty("ConsumeOnSuccessfulUse", "Consume On Successful Use", mConsumeOnSuccessfulUse);
	RegisterVector3Property("HeldPosition", "Held Position", mHeldPosition);
	RegisterVector3Property("HeldRotation", "Held Rotation", mHeldRotation, 1.0f);
	RegisterVector3Property("HeldScale", "Held Scale", mHeldScale, 0.01f, 0.01f, 10.0f);
	RegisterVector3Property("WorldScale", "World Scale", mWorldScale);

	// 所持状態はインベントリ操作から決まるため、確認専用としシーンには保存しない。
	constexpr PropertyFlags runtimeFlags = PropertyFlags::Debug | PropertyFlags::ReadOnly;
	RegisterBoolProperty("IsInInventory", "Inventory", mIsInInventory, runtimeFlags);
	RegisterBoolProperty("IsHeld", "Held", mIsHeld, runtimeFlags);
}

void ItemComponent::Start()
{
	transform = mOwner ? mOwner->GetComponent<Transform>() : nullptr;
	if (!transform)
	{
		return;
	}

	//アイテムをGUIから追加した場合も、取得用レイの対象レイヤーへ自動的に登録する
	if (mOwner->GetLayer() != Layer::Interactable)
	{
		mOwner->SetLayer(Layer::Interactable);
	}

	//ドロップしたときに元の大きさへ戻せるよう、配置時の拡大率を記録する
	if (!mIsInInventory)
	{
		mWorldScale = transform->GetLocalScale();
	}
}

void ItemComponent::OnInteracted()
{
	//引数を渡さない既存の調査処理では、シーン内のプレイヤーを使用者として扱う
	GameObject* player = nullptr;
	if (Scene* scene = SceneManager::GetInstance().GetCurrentScene())
	{
		player = scene->FindGameObject("Player");
	}
	OnInteracted(player);
}

void ItemComponent::OnInteracted(GameObject* interactor)
{
	//取得済みのアイテムを二重に登録しない
	if (mIsInInventory || !interactor)
	{
		return;
	}

	PlayerInventory* inventory = interactor->GetComponent<PlayerInventory>();
	if (!inventory)
	{
		std::cerr << "Item pickup failed: PlayerInventory was not found." << std::endl;
		return;
	}

	//空きスロットの探索や所持上限の判定はインベントリ側へ任せる
	if (!inventory->TryAddItem(this))
	{
		std::cerr << "Item pickup failed: the item could not be added to the inventory." << std::endl;
	}
}

ItemUseResult ItemComponent::Use(const ItemUseContext& context)
{
	//対象を必要とする鍵や工具は、何も調べていない状態では使用できない
	if (!context.target)
	{
		return ItemUseResult::Failed;
	}

	for (const auto& component : context.target->components)
	{
		//使用される側のコンポーネントが、渡されたアイテムを受け付ける
		IItemUseTarget* target = dynamic_cast<IItemUseTarget*>(component.get());
		if (!target)
		{
			continue;
		}

		ItemUseResult result = target->OnItemUsed(*this, context);

		//対象への使用成功後に消費する設定なら、インベントリへ消費を通知する
		if (result == ItemUseResult::Succeeded && mConsumeOnSuccessfulUse)
		{
			return ItemUseResult::Consumed;
		}
		if (result != ItemUseResult::Failed)
		{
			return result;
		}
	}

	return ItemUseResult::Failed;
}

void ItemComponent::SetInventoryState(bool isSelected, Transform* holdAnchor)
{
	if (!mOwner)
	{
		return;
	}

	mIsInInventory = true;
	mIsHeld = isSelected && holdAnchor;

	//所持中のアイテムがレイ判定や移動判定を妨げないようにする
	SetColliderEnabled(false);

	if (Transform* transform = mOwner->GetComponent<Transform>())
	{
		if (holdAnchor)
		{
			//カメラの子にすることで、プレイヤーの視点移動へ追従させる
			transform->SetParent(holdAnchor, false);
		}

		if (mIsHeld)
		{
			transform->SetLocalPosition(mHeldPosition);
			transform->SetLocalRotation(mHeldRotation);
			transform->SetLocalScale(mHeldScale);
		}
	}

	//選択中のアイテムだけを有効にして、画面右下へ3Dモデルとして表示する
	mOwner->SetActive(mIsHeld);
}

void ItemComponent::Drop(const DirectX::SimpleMath::Vector3& worldPosition)
{
	if (!mOwner)
	{
		return;
	}

	if (Transform* transform = mOwner->GetComponent<Transform>())
	{
		//カメラとの親子関係を解除して、指定されたワールド座標へ置き直す
		transform->SetParent(nullptr, true);
		transform->SetWorldPosition(worldPosition);
		transform->SetLocalScale(mWorldScale);
	}

	mIsInInventory = false;
	mIsHeld = false;

	//再び調べて拾えるワールドアイテムの状態へ戻す
	SetColliderEnabled(true);
	mOwner->SetActive(true);
}

void ItemComponent::SetColliderEnabled(bool enabled)
{
	if (!mOwner)
	{
		return;
	}

	for (const auto& component : mOwner->components)
	{
		if (Collider* collider = dynamic_cast<Collider*>(component.get()))
		{
			collider->SetEnable(enabled);
		}
	}
}
