#include "PlayerInventory.h"

#include "Component/Item/ItemComponent.h"
#include "PlayerDetector.h"
#include "CameraComponent.h"
#include "GameObject.h"
#include "InputAction.h"
#include "SceneManager.h"
#include "SoundManager.h"
#include "Transform.h"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <limits>

/**
 * @brief 設定値と確認専用値を登録し、InspectorとJSONで定義を共有する
 * @param owner 所有するゲームオブジェクト
 * @param updateOrder 更新順序
 */
PlayerInventory::PlayerInventory(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
	// 設定値の表示と永続化を同じ定義にまとめ、親クラスのPropertyにも追加する。
	RegisterGameObjectProperty("HoldAnchorUUID", "Hold Anchor", mHoldAnchorReference, PropertyFlags::Serialize);
	// 所持スロットはScene互換用データとして保持するが、PrefabへScene固有UUIDを持ち込まない。
    GetProperties().RegisterCustom("Slots", PropertyType::Custom, PropertyFlags::None, {}, {}, {});
    GetProperties().SetPolicy("Slots", PrefabOverridePolicy::RuntimeOnly);
    GetProperties().RegisterCustom("SelectedSlot", PropertyType::Custom, PropertyFlags::None, {}, {}, {});
    GetProperties().SetPolicy("SelectedSlot", PrefabOverridePolicy::RuntimeOnly);
    RegisterIntProperty("Capacity", "Capacity", mCapacity, 1.0f, 1, (std::numeric_limits<int>::max)(), PropertyFlags::Serialize);
	RegisterFloatProperty("DropForwardDistance", "Drop Forward Distance", mDropForwardDistance, 0.1f, 0.0f, 10.0f);
	RegisterFloatProperty("DropHeight", "Drop Height", mDropHeight, 0.1f, -5.0f, 5.0f);

}

void PlayerInventory::StartRuntime()
{
	//最低1枠を保証し、設定された所持上限に合わせてスロットを作る
	mCapacity = (std::max)(mCapacity, 1);
	mSlots.resize(static_cast<std::size_t>(mCapacity));

	//シーン内の全ゲームオブジェクトが生成された後で保存済みUUIDを参照へ反映する
	const std::size_t loadCount = (std::min)(mSlots.size(), mLoadedSlotUUIDs.size());
	for (std::size_t index = 0; index < loadCount; ++index)
	{
		mSlots[index].SetUUID(mLoadedSlotUUIDs[index]);
	}
	mLoadedSlotUUIDs.clear();

	mSelectedSlot = (std::min)(mSelectedSlot, mSlots.size() - 1);
	ResolveHoldAnchor();
	ApplySelection();
}

void PlayerInventory::UpdateRuntime(float deltaTime)
{
	if (!isEnabled || mSlots.empty())
	{
		return;
	}

	//ホイールまたはゲームパッド左右入力で、所持しているスロットだけを順番に選ぶ
	const float selectionInput = InputAction::GetAxis(SELECT_ITEM_SLOT);
	if (std::fabs(selectionInput) > 0.0001f)
	{
		const std::size_t previousSlot = mSelectedSlot;
		SelectNextOccupiedSlot(selectionInput > 0.0f ? -1 : 1);
		if (mSelectedSlot != previousSlot)
		{
			SoundManager::GetInstance().PlaySE(SE_LABEL::ITEM_CHANGE);
		}
	}

	if (InputAction::Triggered(USE_ITEM))
	{
		UseSelectedItem();
	}

	if (InputAction::Triggered(DROP_ITEM))
	{
		DropSelectedItem();
	}
}

bool PlayerInventory::TryAddItem(ItemComponent* item)
{
	//無効なアイテムと取得済みアイテムは登録しない
	if (!item || item->IsInInventory())
	{
		return false;
	}

	//同じゲームオブジェクトが複数スロットへ入ることを防ぐ
	for (std::size_t index = 0; index < mSlots.size(); ++index)
	{
		if (GetItemAt(index) == item)
		{
			return false;
		}
	}

	//空きがなければワールド上に残し、既存アイテムのドロップを必要とする
	const int freeSlot = FindFirstFreeSlot();
	if (freeSlot < 0)
	{
		std::cout << "Inventory is full. Drop an item before picking up another one." << std::endl;
		return false;
	}

	//取得したアイテムをすぐ確認・使用できるよう、そのスロットを選択状態にする
	mSlots[static_cast<std::size_t>(freeSlot)].Set(item->GetOwner());
	mSelectedSlot = static_cast<std::size_t>(freeSlot);

	ApplySelection();
	SoundManager::GetInstance().PlaySE(SE_LABEL::ITEM_PICK_UP);
	std::cout << "Picked up: " << item->GetDisplayName() << std::endl;
	return true;
}

bool PlayerInventory::SelectSlot(std::size_t slotIndex)
{
	if (slotIndex >= mSlots.size() || slotIndex == mSelectedSlot)
	{
		return false;
	}

	mSelectedSlot = slotIndex;
	ApplySelection();
	return true;
}

bool PlayerInventory::UseSelectedItem()
{
	ItemComponent* item = GetSelectedItem();
	if (!item)
	{
		return false;
	}

	//鍵や工具の使用対象として、カメラ前方で現在調べているオブジェクトを取得する
	PlayerDetector* detector = mOwner->GetComponent<PlayerDetector>();
	if (!detector)
	{
		std::cerr << "detector is Null" << std::endl;
		return false;
	}

	ItemUseContext context{};
	context.user = mOwner;
	context.target = detector->FindInteractableObject();

	//投擲物などがカメラの位置と向きを使用できるよう、使用時の情報を渡す
	Transform* holdAnchor = ResolveHoldAnchor();
	Transform* itemTransform = item->GetOwner() ? item->GetOwner()->GetComponent<Transform>() : nullptr;
	if (itemTransform)
	{
		context.useOrigin = itemTransform->GetWorldPosition();
	}
	if (holdAnchor)
	{
		context.useDirection = holdAnchor->GetForward();
	}
	else if (mTransform)
	{
		context.useDirection = mTransform->GetForward();
	}

	const ItemUseResult result = item->Use(context);

	//消費型アイテムはスロットから外し、シーン上のゲームオブジェクトも破棄する
	if (result == ItemUseResult::Consumed)
	{
		RemoveSelectedItem(true);
	}
	//投げるアイテムはゲームオブジェクトを残したまま、スロットからだけ取り除く
	else if (result == ItemUseResult::Released)
	{
		RemoveSelectedItem(false);
	}
	return result != ItemUseResult::Failed;
}

bool PlayerInventory::DropSelectedItem()
{
	ItemComponent* item = GetSelectedItem();
	if (!item || !mTransform)
	{
		return false;
	}

	//上下方向を無視したプレイヤーの前方を、アイテムの配置方向として使用する
	DirectX::SimpleMath::Vector3 forward = mTransform->GetForward();
	forward.y = 0.0f;
	if (forward.LengthSquared() <= 0.000001f)
	{
		forward = DirectX::SimpleMath::Vector3::UnitZ;
	}
	else
	{
		forward.Normalize();
	}

	//身体との重なりを避けるため、プレイヤーの少し前方かつ足元付近へ置く
	const DirectX::SimpleMath::Vector3 dropPosition = mTransform->GetWorldPosition() +
		forward * mDropForwardDistance + DirectX::SimpleMath::Vector3::Up * mDropHeight;

	//先にスロット参照を外してから、アイテムをワールド状態へ戻す
	mSlots[mSelectedSlot].Clear();
	item->Drop(dropPosition);
	SoundManager::GetInstance().PlaySE(SE_LABEL::ITEM_DROP);
	SelectNextOccupiedSlot(1);
	std::cout << "Dropped: " << item->GetDisplayName() << std::endl;
	return true;
}

ItemComponent* PlayerInventory::GetSelectedItem() const
{
	return GetItemAt(mSelectedSlot);
}

int PlayerInventory::GetItemCount() const
{
	int count = 0;
	for (std::size_t index = 0; index < mSlots.size(); ++index)
	{
		if (GetItemAt(index))
		{
			++count;
		}
	}
	return count;
}

Transform* PlayerInventory::ResolveHoldAnchor()
{
	//インスペクターまたはJSONで指定済みの参照を優先する
	if (GameObject* anchorObject = mHoldAnchorReference.Get())
	{
		return anchorObject->GetComponent<Transform>();
	}

	//未指定ならプレイヤーの子からCameraComponentを持つオブジェクトを探す
	if (mOwner)
	{
		for (GameObject* child : mOwner->GetChildren())
		{
			if (child && child->GetComponent<CameraComponent>())
			{
				mHoldAnchorReference.Set(child);
				return child->GetComponent<Transform>();
			}
		}
	}

	//子から見つからない場合は、従来のCamera0という名前を最後の候補にする
	Scene* scene = SceneManager::GetInstance().GetCurrentScene();
	GameObject* cameraObject = scene ? scene->FindGameObject("Camera0") : nullptr;
	if (cameraObject)
	{
		mHoldAnchorReference.Set(cameraObject);
		return cameraObject->GetComponent<Transform>();
	}
	return nullptr;
}

ItemComponent* PlayerInventory::GetItemAt(std::size_t slotIndex) const
{
	if (slotIndex >= mSlots.size())
	{
		return nullptr;
	}
	GameObject* itemObject = mSlots[slotIndex].Get();
	return itemObject ? itemObject->GetComponent<ItemComponent>() : nullptr;
}

int PlayerInventory::FindFirstFreeSlot() const
{
	for (std::size_t index = 0; index < mSlots.size(); ++index)
	{
		//参照先が削除されている場合も空きスロットとして再利用する
		if (!GetItemAt(index))
		{
			return static_cast<int>(index);
		}
	}
	return -1;
}

void PlayerInventory::ApplySelection()
{
	Transform* holdAnchor = ResolveHoldAnchor();

	//選択中の1個だけを表示し、それ以外の所持アイテムは非表示にする
	for (std::size_t index = 0; index < mSlots.size(); ++index)
	{
		if (ItemComponent* item = GetItemAt(index))
		{
			item->SetInventoryState(index == mSelectedSlot, holdAnchor);
		}
	}
}

void PlayerInventory::SelectNextOccupiedSlot(int direction)
{
	if (mSlots.empty() || GetItemCount() == 0)
	{
		mSelectedSlot = 0;
		return;
	}

	//配列の端から反対側へ循環しながら、アイテムが存在するスロットを探す
	const int slotCount = static_cast<int>(mSlots.size());
	const int step = direction < 0 ? -1 : 1;
	int candidate = static_cast<int>(mSelectedSlot);	//これから中身を確認するスロット番号
	for (int attempt = 0; attempt < slotCount; ++attempt)
	{
		candidate = (candidate + step + slotCount) % slotCount;
		if (GetItemAt(static_cast<std::size_t>(candidate)))
		{
			SelectSlot(static_cast<std::size_t>(candidate));
			return;
		}
	}
}

void PlayerInventory::RemoveSelectedItem(bool destroyItem)
{
	ItemComponent* item = GetSelectedItem();
	if (!item)
	{
		return;
	}

	mSlots[mSelectedSlot].Clear();
	if (destroyItem && item->GetOwner())
	{
		item->GetOwner()->Destroy();
	}
	SelectNextOccupiedSlot(1);
}

void PlayerInventory::DebugComponent()
{
	Component::DebugComponent();
	int capacity = mCapacity;
	if (ImGui::DragInt("Capacity", &capacity, 1, 1, 20))
	{
		//所持中のアイテムを失わないよう、詰め直してから容量を変更する
		ItemComponent* selectedItem = GetSelectedItem();
		std::vector<GameObject*> ownedItemObjects;
		for (std::size_t index = 0; index < mSlots.size(); ++index)
		{
			if (ItemComponent* item = GetItemAt(index))
			{
				ownedItemObjects.push_back(item->GetOwner());
			}
		}

		capacity = (std::max)(capacity, GetItemCount());
		mCapacity = capacity;
		mSlots.clear();
		mSlots.resize(static_cast<std::size_t>(mCapacity));
		mSelectedSlot = 0;
		for (std::size_t index = 0; index < ownedItemObjects.size(); ++index)
		{
			mSlots[index].Set(ownedItemObjects[index]);
			if (ownedItemObjects[index] == (selectedItem ? selectedItem->GetOwner() : nullptr))
			{
				mSelectedSlot = index;
			}
		}
        ApplySelection();
        GetProperties().NotifyUserEdited("Capacity");
    }

    if (mHoldAnchorReference.DebugGUI("Hold Anchor"))
    {
        ApplySelection();
        GetProperties().NotifyUserEdited("HoldAnchorUUID");
    }
	ImGui::Text("Items: %d / %d", GetItemCount(), mCapacity);

	for (std::size_t index = 0; index < mSlots.size(); ++index)
	{
		ItemComponent* item = GetItemAt(index);
		ImGui::PushID(static_cast<int>(index));
		const std::string label = std::to_string(index + 1) + ": " +
			(item ? item->GetDisplayName() : "Empty");
		if (ImGui::Selectable(label.c_str(), index == mSelectedSlot))
		{
			SelectSlot(index);
		}
		ImGui::PopID();
	}

	if (ImGui::Button("Use Selected Item"))
	{
		UseSelectedItem();
	}
	ImGui::SameLine();
	if (ImGui::Button("Drop Selected Item"))
	{
		DropSelectedItem();
	}
}

void PlayerInventory::LoadComponent(const nlohmann::json& compJson)
{
	Component::LoadComponent(compJson);
	mSelectedSlot = static_cast<std::size_t>((std::max)(compJson.value("SelectedSlot", 0), 0));


	mHoldAnchorReference.SetUUID(compJson.value("HoldAnchorUUID", std::string{}));

	//この時点では他のゲームオブジェクトが未生成の場合があるため、UUIDだけ一時保存する
	mLoadedSlotUUIDs.clear();
	if (compJson.contains("Slots") && compJson["Slots"].is_array())
	{
		for (const auto& slotJson : compJson["Slots"])
		{
			mLoadedSlotUUIDs.push_back(slotJson.is_string() ? slotJson.get<std::string>() : std::string{});
		}
	}
}

nlohmann::json PlayerInventory::SaveComponent()
{
	auto compJson = Component::SaveComponent();

	compJson["SelectedSlot"] = static_cast<int>(mSelectedSlot);


	compJson["HoldAnchorUUID"] = mHoldAnchorReference.GetUUID();
	compJson["Slots"] = nlohmann::json::array();
    if (mSlots.empty())
    {
        // Editロード直後はRuntimeスロットが未展開なので、元の保存UUIDをSnapshotから失わない。
        for (const auto& uuid : mLoadedSlotUUIDs) compJson["Slots"].push_back(uuid);
    }
    else
    {
        for (const GameObjectReference& slot : mSlots) compJson["Slots"].push_back(slot.GetUUID());
    }
	return compJson;
}
