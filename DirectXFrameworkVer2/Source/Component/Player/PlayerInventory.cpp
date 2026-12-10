#include "PlayerInventory.h"
#include "Physics/MathUtility.h"

#include "Component/Animation/Animator.h"
#include "Component/Animation/LimbIK.h"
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
 * @brief 設定値をプロパティとして登録し、Inspector と JSON で定義を共有する
 * @param owner 所有するゲームオブジェクト
 * @param updateOrder 更新順序
 */
PlayerInventory::PlayerInventory(GameObject* owner, int updateOrder)
	: Component(owner, updateOrder)
{
	// 設定値の表示と永続化を同じ定義にまとめ、親クラスのPropertyにも追加する。
	RegisterIntProperty("Capacity", "最大アイテム数", mCapacity, 1.0f, 1, (std::numeric_limits<int>::max)(), PropertyFlags::Serialize);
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

/**
 * @details
 * - 所持しているスロットだけを入力で選択し、選択が変わったときに効果音を再生する。
 * - 入力に応じて選択中の持ち物を使用する。
 * - 使用後も手に持っているアイテムから手先の目標を渡す。
 */
void PlayerInventory::UpdateRuntime()
{
	if (!mIsEnabled || mSlots.empty())
	{
		return;
	}

	//ホイールまたはゲームパッド左右入力で、所持しているスロットだけを順番に選ぶ
	const int selectionDirection = ReadSlotSelectionDirection();
	if (selectionDirection != 0)
	{
		const std::size_t previousSlot = mSelectedSlot;
		SelectNextOccupiedSlot(selectionDirection);
		if (mSelectedSlot != previousSlot)
		{
			SoundManager::GetInstance().PlaySE(SELabel::ItemChange);
		}
	}

	if (InputAction::Triggered(Action::UseItem))
	{
		UseSelectedItem();
	}

	UpdateHandRequests();
}

void PlayerInventory::UpdateEditor(float)
{
	if (SceneManager::GetInstance().IsPaused()) UpdateHandRequests();
}

void PlayerInventory::LateUpdateRuntime(float)
{
	PlaceHeldItems();
}

void PlayerInventory::LateUpdateEditor(float)
{
	if (SceneManager::GetInstance().IsPaused()) PlaceHeldItems();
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

	//空きがなければ取得せず、アイテムをワールド上に残す
	const int freeSlot = FindFirstFreeSlot();
	if (freeSlot < 0)
	{
		std::cout << "Inventory is full." << std::endl;
		return false;
	}

	//取得したアイテムをすぐ確認・使用できるよう、そのスロットを選択状態にする
	mSlots[static_cast<std::size_t>(freeSlot)].Set(item->GetOwner());
	mSelectedSlot = static_cast<std::size_t>(freeSlot);

	ApplySelection();
	SoundManager::GetInstance().PlaySE(SELabel::ItemPickUp);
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

/**
 * @brief 指定済み参照を優先し、未指定なら所有プレイヤーの子から保持位置を探す
 * @return アイテムの保持位置。取得できなければnullptr
 */
Transform* PlayerInventory::ResolveHoldAnchor()
{
	//インスペクターまたはJSONで指定済みの参照を優先する
	if (GameObject* anchorObject = mHoldAnchorReference.Get())
	{
		return anchorObject->GetComponent<Transform>();
	}

	//カメラ名が変わっても正しい保持位置を使えるよう、所有プレイヤーの子から探す。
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

	std::cerr << "PlayerInventory: CameraComponent was not found among Player children." << std::endl;
	return nullptr;
}

/**
 * @brief ホイールと十字キーの入力から、今フレームに選択スロットを動かす方向を求める
 * @return 前のスロットへ動かすなら-1、次のスロットへ動かすなら1、入力が無ければ0
 */
int PlayerInventory::ReadSlotSelectionDirection() const
{
	// ホイールは回したフレームにだけ回転量が入るため、連続で回した分もそのまま切り替えに使える。
	// ホイールを奥へ回すと正の値になり、前のスロットへ戻す操作として扱う。
	const float wheelInput = InputAction::GetAxis(Action::SelectItemSlot);
	if (std::fabs(wheelInput) > MathUtility::ZeroEpsilon)
	{
		return wheelInput > 0.0f ? -1 : 1;
	}

	// 十字キーは押し続けても1回だけ切り替わるよう、押した瞬間だけを入力として扱う。
	if (InputAction::Triggered(Action::SelectPreviousItemSlot))
	{
		return -1;
	}
	if (InputAction::Triggered(Action::SelectNextItemSlot))
	{
		return 1;
	}
	return 0;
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

ItemComponent* PlayerInventory::GetHeldItemWithGrip() const
{
	auto* item = GetSelectedItem();
	// 時計の分針など Grip を設定していない持ち物は、スロット選択で決まる配置を使う。
	if (!item || !item->IsHeld() || !item->HasGripPoint() || item->GetOwner()->IsDestroyed()) return nullptr;
	return item;
}

/**
 * @details
 * - 選択中の持ち物と、補正を担当する右腕を探す。
 * - 手に持つ基準から見た目標を渡し、ワールド座標への変換はカメラ更新後のポーズ計算に任せる。
 */
void PlayerInventory::UpdateHandRequests()
{
	const auto* item = GetHeldItemWithGrip();
	if (!item) return;
	auto* limb = LimbIK::Find(*mOwner, LimbRole::RightArm);
	if (!limb) return;

	//各アイテムで調整した位置に手先の位置と回転が行くようにリクエスト
	LimbIKRequest request;
	request.priority = LimbIKPriority::Hold;
	request.space = LimbIKTargetSpace::AnchorRelative;
	request.anchor = mHoldAnchorReference;
	request.localPosition = item->GetHeldEffectorPosition();
	request.localRotation = item->GetHeldEffectorRotation();
	request.handRotation = LimbIKHandRotation::MatchTarget;
	request.requester = this;
	limb->Request(request);
}

/**
 * @details
 * - 持ち物と手に持つ基準を取り出し、対象がなければ終了する。
 * - 右腕の最終ポーズを使い、取得に失敗した場合はカメラから見た手先の目標を使う。
 * - 持ち物の拡大率を反映した Grip を手先に重ね、基準の子として位置と回転を設定する。
 */
void PlayerInventory::PlaceHeldItems()
{
	using namespace DirectX::SimpleMath;
	auto* item = GetHeldItemWithGrip();
	if (!item)
	{
		mHeldPoseWarning = {};
		return;
	}

	auto* itemTransform = item->GetOwner()->GetTransform();
	const auto* anchorObject = mHoldAnchorReference.Get();
	if (!itemTransform || !anchorObject || anchorObject->IsDestroyed()) return;
	auto* anchor = anchorObject->GetTransform();
	if (!anchor || itemTransform->GetParent() != anchor) return;

	Vector3 targetPosition = item->GetHeldEffectorPosition();
	Quaternion targetRotation = item->GetHeldEffectorRotation();
	const auto* animator = mOwner->GetComponent<Animator>();
	const auto* limb = LimbIK::Find(*mOwner, LimbRole::RightArm);
	std::string_view warning;
	if (animator && animator->GetUpdateOrder() >= GetUpdateOrder())
	{
		warning = "Animator を PlayerInventory より先に更新してください。";
	}
	else if (!limb || !limb->IsEnabled())
	{
		warning = "右腕の LimbIK が有効になっていません。";
	}
	else
	{
		// 右腕の最終ポーズから、描画される手先のワールド行列を受け取る。
		Matrix effectorWorld;
		bool hasEffectorPose = limb->TryGetEffectorWorldMatrix(effectorWorld);

		// 手のボーンのスケールを持ち物の大きさへ移さないよう、ワールド行列を分解して位置と回転だけを使う。
		Vector3 effectorScale;
		Vector3 effectorPosition;
		Quaternion effectorRotation;
		if (hasEffectorPose)
		{
			hasEffectorPose = effectorWorld.Decompose(effectorScale, effectorRotation, effectorPosition);
		}

		if (!hasEffectorPose)
		{
			warning = "最終ポーズから右手の位置と向きを取得できませんでした。";
		}
		else
		{
			//手のひらのワールドでの位置を、カメラから見た位置に変換
			targetPosition = Vector3::Transform(effectorPosition, anchor->GetWorldMatrix().Invert());
			Quaternion worldToAnchor;
			anchor->GetWorldRotation().Inverse(worldToAnchor);
			// DirectX の行ベクトルに合わせ、手先のワールド回転の後に基準の逆回転を掛ける。
			targetRotation = effectorRotation * worldToAnchor;
		}
	}
	if (!warning.empty() && mHeldPoseWarning != warning)
	{
		std::cerr << "PlayerInventory: " << mOwner->GetName() << " " << warning << '\n';
	}
	mHeldPoseWarning = warning;

	// Grip が解決できない場合は持ち物の原点を手先に合わせるので、初期値を単位行列にする。
	Matrix gripToItem = Matrix::Identity;
	item->TryGetGripToItemMatrix(gripToItem);

	// 原点から Grip までの距離は持ち物の拡大率に応じて変わる。Grip の向きは設定した回転を使う。
	gripToItem.Translation(gripToItem.Translation() * itemTransform->GetLocalScale());

	const Matrix effectorToAnchor = Matrix::CreateFromQuaternion(targetRotation) * Matrix::CreateTranslation(targetPosition);

	//持ち物のローカル座標をカメラから見たローカル座標に直す
	const Matrix itemToAnchor = gripToItem.Invert() * effectorToAnchor;

	itemTransform->SetLocalPosition(itemToAnchor.Translation());
	itemTransform->SetLocalRotation(Quaternion::CreateFromRotationMatrix(itemToAnchor));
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
	if (ImGui::DragInt("最大アイテム数", &capacity, 1, 1, 20))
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
	}

	if (mHoldAnchorReference.DebugGUI("手持ちの基準位置"))
	{
		ApplySelection();
	}
	ImGui::Text("アイテム: %d / %d", GetItemCount(), mCapacity);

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

	if (ImGui::Button("選択中のアイテムを使用"))
	{
		UseSelectedItem();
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
	for (const GameObjectReference& slot : mSlots)
	{
		compJson["Slots"].push_back(slot.GetUUID());
	}
	return compJson;
}
