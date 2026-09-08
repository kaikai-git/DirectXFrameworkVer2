#include "ItemComponent.h"

#include "IItemUseTarget.h"
#include "PlayerInventory.h"
#include "Collider.h"
#include "GameObject.h"
#include "SceneManager.h"
#include "Transform.h"
#include <algorithm>
#include <cstring>
#include <iostream>

namespace
{
	//std::stringをImGuiの文字列入力欄として編集する
	void DrawStringInput(const char* label, std::string& value)
	{
		char buffer[256]{};
		strncpy_s(buffer, value.c_str(), _TRUNCATE);
		if (ImGui::InputText(label, buffer, sizeof(buffer)))
		{
			value = buffer;
		}
	}
}

ItemComponent::ItemComponent(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
	componentName = "ItemComponent";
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

void ItemComponent::DebugComponent()
{
	DrawStringInput("Item Id", mItemId);
	DrawStringInput("Display Name", mDisplayName);
	DrawStringInput("Description", mDescription);

	int itemTypeIndex = static_cast<int>(mItemType);
	if (ImGui::Combo("Item Type", &itemTypeIndex, ITEM_TYPE_NAMES, static_cast<int>(ItemType::Count)))
	{
		mItemType = static_cast<ItemType>(itemTypeIndex);
	}

	ImGui::Checkbox("Consume On Successful Use", &mConsumeOnSuccessfulUse);
	ImGui::DragFloat3("Held Position", &mHeldPosition.x, 0.01f);
	ImGui::DragFloat3("Held Rotation", &mHeldRotation.x, 1.0f);
	ImGui::DragFloat3("Held Scale", &mHeldScale.x, 0.01f, 0.01f, 10.0f);
	ImGui::Text("Inventory: %s", mIsInInventory ? "true" : "false");
	ImGui::Text("Held: %s", mIsHeld ? "true" : "false");
}

void ItemComponent::LoadComponent(const nlohmann::json& compJson)
{
	mItemId = compJson.value("ItemId", mItemId);
	mDisplayName = compJson.value("DisplayName", mDisplayName);
	mDescription = compJson.value("Description", mDescription);
	mItemType = static_cast<ItemType>(std::clamp(
		compJson.value("ItemType", static_cast<int>(mItemType)),
		0,
		static_cast<int>(ItemType::Count) - 1));
	mConsumeOnSuccessfulUse = compJson.value("ConsumeOnSuccessfulUse", mConsumeOnSuccessfulUse);
	mIsInInventory = compJson.value("IsInInventory", false);
	mIsHeld = compJson.value("IsHeld", false);

	//位置・回転・拡大率に共通するVector3の読み込み処理
	auto loadVector = [&compJson](const char* key, DirectX::SimpleMath::Vector3& value)
	{
		if (!compJson.contains(key))
		{
			return;
		}
		const auto& json = compJson[key];
		value = { json.value("x", value.x), json.value("y", value.y), json.value("z", value.z) };
	};

	loadVector("HeldPosition", mHeldPosition);
	loadVector("HeldRotation", mHeldRotation);
	loadVector("HeldScale", mHeldScale);
	loadVector("WorldScale", mWorldScale);
}

nlohmann::json ItemComponent::SaveComponent()
{
	nlohmann::json compJson;
	compJson["Type"] = componentName;
	compJson["ItemId"] = mItemId;
	compJson["DisplayName"] = mDisplayName;
	compJson["Description"] = mDescription;
	compJson["ItemType"] = static_cast<int>(mItemType);
	compJson["ConsumeOnSuccessfulUse"] = mConsumeOnSuccessfulUse;
	compJson["IsInInventory"] = mIsInInventory;
	compJson["IsHeld"] = mIsHeld;
	compJson["HeldPosition"] = { { "x", mHeldPosition.x }, { "y", mHeldPosition.y }, { "z", mHeldPosition.z } };
	compJson["HeldRotation"] = { { "x", mHeldRotation.x }, { "y", mHeldRotation.y }, { "z", mHeldRotation.z } };
	compJson["HeldScale"] = { { "x", mHeldScale.x }, { "y", mHeldScale.y }, { "z", mHeldScale.z } };
	compJson["WorldScale"] = { { "x", mWorldScale.x }, { "y", mWorldScale.y }, { "z", mWorldScale.z } };
	return compJson;
}
