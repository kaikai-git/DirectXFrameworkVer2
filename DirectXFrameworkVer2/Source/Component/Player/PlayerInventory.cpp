#include "PlayerInventory.h"
#include "Physics/MathUtility.h"

#include "Component/Animation/Animator.h"
#include "Component/Animation/FingerCurl.h"
#include "Component/Animation/LimbIK.h"
#include "Component/Item/ItemComponent.h"
#include "Component/Item/LighterItem.h"
#include "Component/Item/BottleItem.h"
#include "System/GameLoop/GameTime.h"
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
#include <utility>

using namespace DirectX::SimpleMath;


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

/**
 * @details
 * - 右手のスロットを用意し、シーン全体の読み込み後に所持していたアイテムを復元する。
 * - 右手の選択状態と、別に保存された左手のライターの表示をそれぞれ反映する。
 */
void PlayerInventory::StartRuntime()
{
	mActiveHandMotion.reset();
	mInputFrame.reset();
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
	ApplySelection();

	RemoveUnavailableLighter();
	if (auto* lighter = GetLighter())
	{
		lighter->SetInventoryState(true, ResolveHoldAnchor());
	}
}

/**
 * @details
 * - 無効になったライターを左手から外す。
 * - このフレームにまだ操作を受け付けていなければ、右手の持ち替えと使用、左手の点火・消火を処理する。
 * - 使用モーションの経過を進め、左右の持ち物から手先の目標と指の握りの強さを渡す。
 */
void PlayerInventory::UpdateRuntime()
{
	if (mSlots.empty())
	{
		return;
	}

	RemoveUnavailableLighter();
	const auto frame = Time::GetFrameNumber();
	// 同じフレームで更新が重なっても、持ち替えやライターの点火・消火に同じ入力を二度使わない。
	if (mInputFrame != frame)
	{
		mInputFrame = frame;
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

		UpdateItemAim();
		if (InputAction::Triggered(Action::UseItem))
		{
			UseSelectedItem();
		}
		UpdateLighterInput();
	}

	UpdateHandMotion();
	UpdateHandRequests();
}

/**
 * @details
 * - エディターの Pause 中に、無効になったライターを外し、左右の手先の目標と指の握りの強さを渡し直す。
 */
void PlayerInventory::UpdateEditor(float)
{
	if (SceneManager::GetInstance().IsPaused())
	{
		RemoveUnavailableLighter();
		ValidateHandMotion();
		UpdateHandRequests();
	}
}

/**
 * @details
 * - 使用対象と、最終ポーズで採用した右腕の優先度を確認し、演出に手を取られた動きを取り消す。
 * - 左右の持ち物を最終ポーズに合わせ、予約されていればその瓶の位置から一度だけ投げる。
 */
void PlayerInventory::LateUpdateRuntime(float)
{
	if (ValidateHandMotion())
	{
		const auto* limb = LimbIK::Find(*mOwner, LimbRole::RightArm);
		if (!limb || limb->GetActivePriority() != LimbIKPriority::Use) mActiveHandMotion.reset();
	}
	PlaceHeldItems();
	UseHandMotionItem();
}

void PlayerInventory::LateUpdateEditor(float)
{
	 PlaceHeldItems();
}

/**
 * @details
 * - 取得済みのアイテムは受け付けず、ライターとそれ以外で取得先を分ける。
 * - 取得できたときだけ、効果音を再生して取得したアイテムを記録する。
 */
bool PlayerInventory::TryAddItem(ItemComponent* item)
{
	if (!item || item->IsInInventory()) return false;

	if (auto* lighter = dynamic_cast<LighterItem*>(item))
	{
		if (!TryAddLighter(*lighter)) return false;
	}
	else if (!TryAddToSlot(*item))
	{
		return false;
	}

	SoundManager::GetInstance().PlaySE(SELabel::ItemPickUp);
	std::cout << "Picked up: " << item->GetDisplayName() << std::endl;
	return true;
}

/**
 * @details
 * - 元のライターが無効なら参照を外し、左手が埋まっているときは取得せずに終了する。
 * - 取得先のカメラを確認してから UUID を保持し、ライターを左手の持ち物として表示する。
 */
bool PlayerInventory::TryAddLighter(LighterItem& lighter)
{
	RemoveUnavailableLighter();
	if (!mLighter.GetUUID().empty()) return false;

	auto* object = lighter.GetOwner();

	auto* holdAnchor = ResolveHoldAnchor();
	if (!holdAnchor) return false;

	mLighter.Set(object);
	lighter.SetInventoryState(true, holdAnchor);
	return true;
}

/**
 * @details
 * - 同じアイテムが登録済みか、空きスロットがなければ取得せずに終了する。
 * - 空きスロットに登録し、右手に表示するアイテムを切り替える。
 */
bool PlayerInventory::TryAddToSlot(ItemComponent& item)
{

	//同じゲームオブジェクトが複数スロットへ入ることを防ぐ
	for (std::size_t index = 0; index < mSlots.size(); ++index)
	{
		if (GetItemAt(index) == &item)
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
	mSlots[static_cast<std::size_t>(freeSlot)].Set(item.GetOwner());
	mSelectedSlot = static_cast<std::size_t>(freeSlot);

	ApplySelection();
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

/**
 * @details
 * - 使用モーションを持つアイテムでは、対象と右腕を確認して定義の写しを再生状態へ保存する。
 * - モーションのないアイテムでは、調べている対象へ従来どおり即時に使用する。
 */
bool PlayerInventory::UseSelectedItem()
{
	UpdateItemAim();
	ItemComponent* item = GetSelectedItem();
	if (!item)
	{
		return false;
	}

	if (const auto* bottle = dynamic_cast<const BottleItem*>(item); bottle && !bottle->IsAiming()) return false;
	if (mActiveHandMotion) return false;
	if (const auto* motion = item->GetUseMotion())
	{
		const auto* limb = LimbIK::Find(*mOwner, LimbRole::RightArm);
		const auto* animator = mOwner->GetComponent<Animator>();
		Vector3 position;
		Quaternion rotation;
		if (!SceneManager::GetInstance().IsSimulationRunning() || !item->IsHeld() || !item->HasGripPoint() ||
			!limb || !limb->IsEnabled() || !animator || !animator->IsEnabled() || !animator->HasSkeleton() ||
			!ResolveHoldAnchor() || !HandMotion::TryEvaluate(*motion, 0.0f, position, rotation)) return false;
		ActiveHandMotion active;
		active.definition = *motion;
		if (const auto* bottle = dynamic_cast<const BottleItem*>(item))
		{
			active.elapsed = bottle->GetAimElapsed();
			if (active.elapsed > 0.0f) active.previousElapsed = active.elapsed;
		}
		active.item.Set(item->GetOwner());
		mActiveHandMotion = std::move(active);
		return true;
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
	if (auto* itemTransform = item->GetOwner()->GetTransform())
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
 * @details
 * - 保存されたGameObject参照が解決できれば、そのTransformを返す。
 * - 参照先がなければプレイヤーの直下からカメラを探して参照を保持し、見つからなければログを出す。
 */
Transform* PlayerInventory::ResolveHoldAnchor()
{
	//インスペクターまたはJSONで指定済みの参照を優先する
	if (GameObject* anchorObject = mHoldAnchorReference.Get())
	{
		return anchorObject->GetComponent<Transform>();
	}

	//カメラ名が変わっても正しい保持位置を使えるよう、所有プレイヤーの子から探す。
	if (const auto* camera = mOwner->GetComponentInChildren<CameraComponent>())
	{
		auto* cameraObject = camera->GetOwner();
		mHoldAnchorReference.Set(cameraObject);
		return cameraObject->GetTransform();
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
	// 持ち替えた瞬間に取り消し、元の瓶を選び直しても投擲が再開しないようにする。
	mActiveHandMotion.reset();
	Transform* holdAnchor = ResolveHoldAnchor();

	//選択中の1個だけを表示し、それ以外の所持アイテムは非表示にする
	for (std::size_t index = 0; index < mSlots.size(); ++index)
	{
		if (ItemComponent* item = GetItemAt(index))
		{
			item->SetInventoryState(index == mSelectedSlot, holdAnchor);
			if (auto* bottle = dynamic_cast<BottleItem*>(item)) bottle->SetAiming(false);
		}
	}
}

/**
 * @details
 * - 参照先がなく、破棄予定、またはワールドで無効な場合は左手が空いているものとして扱う。
 * - 参照先に有効なライターのコンポーネントがある場合だけ取得する。
 */
LighterItem* PlayerInventory::GetLighter() const
{
	auto* object = mLighter.Get();
	if (!object || object->IsDestroyed() || !object->IsActive()) return nullptr;
	auto* lighter = object->GetComponent<LighterItem>();
	if (!lighter || !lighter->IsEnabled()) return nullptr;
	return lighter;
}

/**
 * @details
 * - 左手の参照を調べ、有効なライターなら所持を続ける。
 * - 無効になったライターをカメラと所持状態から外し、再び有効になるまで表示しない。
 * - 左手の参照を空にする。
 */
void PlayerInventory::RemoveUnavailableLighter()
{
	if (mLighter.GetUUID().empty() || GetLighter()) return;

	if (auto* object = mLighter.Get(); object && !object->IsDestroyed())
	{
		if (auto* lighter = object->GetComponent<LighterItem>(); lighter && lighter->IsInInventory())
		{
			lighter->DeactivateFromInventory();
		}
	}
	mLighter.Clear();
}

/**
 * @details
 * - プレイヤー操作の点火・消火入力を読み、左手にライターがあれば状態を切り替える。
 */
void PlayerInventory::UpdateLighterInput()
{
	if (!InputAction::Triggered(Action::ToggleLighter)) return;

	if (auto* lighter = GetLighter())
	{
		// ライターの点火・消火は、右手用の照準先や投擲方向を必要としない。
		ItemUseContext context{};
		context.user = mOwner;
		lighter->Use(context);
	}
}

/**
 * @details
 * - 入力後の左手と右手の持ち物を取得する。
 * - 手ごとの IK と指の補正に、同じ持ち物の設定を渡す。
 */
void PlayerInventory::UpdateHandRequests()
{
	const ItemComponent* leftItem = GetLighter();
	const ItemComponent* rightItem = GetSelectedItem();
	RequestHandPose(leftItem, LimbRole::LeftArm);
	RequestHandPose(rightItem, LimbRole::RightArm);
	RequestFingerCurl(leftItem, LimbRole::LeftArm);
	RequestFingerCurl(rightItem, LimbRole::RightArm);
}

/**
 * @details
 * - 手に持っていて Grip が設定されたアイテムを対象とし、指定された腕の LimbIK を取得する。
 * - 右腕の使用モーションがあれば、その時刻の目標を「使う」優先度で指定する。
 * - 手に持つ基準から見た目標を渡し、ワールド座標への変換はカメラ更新後のポーズ計算に任せる。
 */
void PlayerInventory::RequestHandPose(const ItemComponent* item, LimbRole role)
{
	// 時計の分針など Grip のない持ち物にはスロット選択時の配置を使う。
	if (!item || !item->IsHeld() || !item->HasGripPoint() || item->GetOwner()->IsDestroyed()) return;
	auto* limb = LimbIK::Find(*mOwner, role);
	if (!limb) return;

	// アイテムごとの持ち方に合わせ、手先の位置と向きを指定する。
	LimbIKRequest request;
	request.priority = LimbIKPriority::Hold;
	request.space = LimbIKTargetSpace::AnchorRelative;
	request.anchor = mHoldAnchorReference;
	request.localPosition = item->GetHeldEffectorPosition();
	request.localRotation = item->GetHeldEffectorRotation();
	request.handRotation = LimbIKHandRotation::MatchTarget;
	request.requester = this;
	if (role == LimbRole::RightArm)
	{
		if (const auto* bottle = dynamic_cast<const BottleItem*>(item))
				bottle->TryGetAimPose(request.localPosition, request.localRotation);
	}
	if (role == LimbRole::RightArm && mActiveHandMotion)
	{
		if (!HandMotion::TryEvaluate(mActiveHandMotion->definition, mActiveHandMotion->elapsed,
			request.localPosition, request.localRotation)) return;
		request.priority = LimbIKPriority::Use;
	}
	limb->Request(request);
}

/**
 * @details
 * - グリップポイントが設定され、表示中のアイテムを対象にする。
 * - 指定された手の FingerCurl を探し、アイテムが持つ握りの強さを渡す。
 */
void PlayerInventory::RequestFingerCurl(const ItemComponent* item, LimbRole role)
{
	// 手が空いたフレームはリクエストを省き、指をクリップのポーズへ戻す。
	if (!item || !item->IsHeld() || !item->HasGripPoint()) return;
	const auto* heldObject = item->GetOwner();
	if (!heldObject || heldObject->IsDestroyed() || !heldObject->IsActive()) return;

	if (auto* fingerCurl = FingerCurl::Find(*mOwner, role))
	{
		fingerCurl->SubmitGripCurl(item->GetGripCurl());
	}
}

void PlayerInventory::PlaceHeldItems()
{
	PlaceHeldItem(GetLighter(), LimbRole::LeftArm, mLeftHeldPoseWarning);
	PlaceHeldItem(GetSelectedItem(), LimbRole::RightArm, mRightHeldPoseWarning);
}

/**
 * @details
 * - 持ち物と手に持つ基準を取り出し、対象がなければ終了する。
 * - 指定された腕の最終ポーズを使い、取得に失敗した場合はカメラから見た手先の目標を使う。
 * - 持ち物の拡大率を反映した Grip を手先に重ね、基準の子として位置と回転を設定する。
 */
void PlayerInventory::PlaceHeldItem(const ItemComponent* item, LimbRole role, std::string_view& previousWarning)
{
	if (!item || !item->IsHeld() || !item->HasGripPoint() || item->GetOwner()->IsDestroyed())
	{
		previousWarning = {};
		return;
	}

	auto* itemTransform = item->GetOwner()->GetTransform();
	const auto* anchorObject = mHoldAnchorReference.Get();
	if (!itemTransform || !anchorObject || anchorObject->IsDestroyed()) return;
	auto* anchor = anchorObject->GetTransform();
	if (!anchor || itemTransform->GetParent() != anchor) return;

	Vector3 targetPosition = item->GetHeldEffectorPosition();
	Quaternion targetRotation = item->GetHeldEffectorRotation();
	if (role == LimbRole::RightArm)
	{
		if (const auto* bottle = dynamic_cast<const BottleItem*>(item)) bottle->TryGetAimPose(targetPosition, targetRotation);
	}
	if (role == LimbRole::RightArm && mActiveHandMotion)
	{
		HandMotion::TryEvaluate(mActiveHandMotion->definition, mActiveHandMotion->elapsed, targetPosition, targetRotation);
	}
	const auto* animator = mOwner->GetComponent<Animator>();
	const auto* limb = LimbIK::Find(*mOwner, role);
	std::string_view warning;
	if (animator && animator->GetUpdateOrder() >= GetUpdateOrder())
	{
		warning = "Animator を PlayerInventory より先に更新してください。";
	}
	else if (!limb || !limb->IsEnabled())
	{
		warning = "LimbIK が有効になっていません。";
	}
	else
	{
		// 担当する腕の最終ポーズから、描画される手先のワールド行列を受け取る。
		Matrix effectorWorld;
		// 手のボーンのスケールを持ち物の大きさへ移さないよう、ワールド行列を分解して位置と回転だけを使う。
		Vector3 effectorScale;
		Vector3 effectorPosition;
		Quaternion effectorRotation;
		if (limb->TryGetEffectorWorldMatrix(effectorWorld) &&
			effectorWorld.Decompose(effectorScale, effectorRotation, effectorPosition))
		{
			//手のひらのワールドでの位置を、カメラから見た位置に変換
			targetPosition = Vector3::Transform(effectorPosition, anchor->GetWorldMatrix().Invert());
			Quaternion worldToAnchor;
			anchor->GetWorldRotation().Inverse(worldToAnchor);
			// DirectX の行ベクトルに合わせ、手先のワールド回転の後に基準の逆回転を掛ける。
			targetRotation = effectorRotation * worldToAnchor;
		}
		else
		{
			warning = "最終ポーズから手先の位置と向きを取得できませんでした。";
		}
	}
	if (!warning.empty() && previousWarning != warning)
	{
		const char* handName = role == LimbRole::LeftArm ? "左手" : "右手";
		std::cerr << "PlayerInventory: " << mOwner->GetName() << " " << handName << " " << warning << '\n';
	}
	previousWarning = warning;

	const Matrix itemToAnchor = item->GetHeldItemToAnchorMatrix(targetPosition, targetRotation);

	itemTransform->SetLocalPosition(itemToAnchor.Translation());
	itemTransform->SetLocalRotation(Quaternion::CreateFromRotationMatrix(itemToAnchor));
}

/**
 * @details
 * - 指定方向に最大1周し、アイテムが入っている最初のスロットを選択する。
 * - アイテムが入っているスロットがなければ、選択位置を先頭に戻す。
 */
void PlayerInventory::SelectNextOccupiedSlot(int direction)
{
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
	mSelectedSlot = 0;
}

void PlayerInventory::RemoveSelectedItem(bool destroyItem)
{
	ItemComponent* item = GetSelectedItem();
	if (!item)
	{
		return;
	}

	mSlots[mSelectedSlot].Clear();
	if (destroyItem)
	{
		item->GetOwner()->Destroy();
	}
	SelectNextOccupiedSlot(1);
}

/**
 * @details
 * - 容量が変わったときは右手のアイテムと選択を保持して、スロットを詰め直す。
 * - 手持ちの基準を変更したときは、左右の持ち物に新しい基準を反映する。
 * - 左手の所持状況と右手のスロットを表示し、右手の選択・使用を受け付ける。
 */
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
		if (auto* lighter = GetLighter())
		{
			lighter->SetInventoryState(true, ResolveHoldAnchor());
		}
	}
	const auto* lighter = GetLighter();
	ImGui::Text("左手のライター: %s", lighter ? lighter->GetDisplayName().c_str() : "なし");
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

/**
 * @details
 * - 手持ちの基準と左手のライターを UUID の参照として読み込む。
 * - 右手の選択とスロットの UUID を読み込み、スロットの復元はシーンの読み込み完了まで待つ。
 */
void PlayerInventory::LoadComponent(const nlohmann::json& compJson)
{
	Component::LoadComponent(compJson);
	mActiveHandMotion.reset();
	mSelectedSlot = static_cast<std::size_t>((std::max)(compJson.value("SelectedSlot", 0), 0));


	mHoldAnchorReference.SetUUID(compJson.value("HoldAnchorUUID", std::string{}));
	mLighter.SetUUID(compJson.value("LighterUUID", std::string{}));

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

/**
 * @details
 * - 手持ちの基準と左手のライターの UUID を保存する。
 * - 右手の選択とスロットの UUID を、左手の参照とは別に保存する。
 */
nlohmann::json PlayerInventory::SaveComponent()
{
	auto compJson = Component::SaveComponent();

	compJson["SelectedSlot"] = static_cast<int>(mSelectedSlot);


	compJson["HoldAnchorUUID"] = mHoldAnchorReference.GetUUID();
	compJson["LighterUUID"] = mLighter.GetUUID();
	compJson["Slots"] = nlohmann::json::array();
	for (const GameObjectReference& slot : mSlots)
	{
		compJson["Slots"].push_back(slot.GetUUID());
	}
	return compJson;
}

/**
 * @details
 * - 開始時の UUID が現在の選択と一致し、瓶が有効な所持品かを調べる。
 * - 対象または操作する右腕が失われていれば再生状態を捨てる。
 */
bool PlayerInventory::ValidateHandMotion()
{
	if (!mActiveHandMotion) return false;
	const auto* object = mActiveHandMotion->item.Get();
	const auto* item = GetSelectedItem();
	const auto* limb = LimbIK::Find(*mOwner, LimbRole::RightArm);
	const auto* animator = mOwner->GetComponent<Animator>();
	if (!object || object->IsDestroyed() || !object->IsActive() || !item || item->GetOwner() != object ||
		!item->IsEnabled() || !item->IsHeld() || !limb || !limb->IsEnabled() ||
		!animator || !animator->IsEnabled() || !animator->HasSkeleton()) mActiveHandMotion.reset();
	// エディターのPause中は入力を読まず姿勢を保ち、Playで構えを離したときだけ使用前の投擲を取り消す。
	if (mActiveHandMotion && !SceneManager::GetInstance().IsPaused() && dynamic_cast<const BottleItem*>(item) &&
		!InputAction::Pressed(Action::AimItem)) mActiveHandMotion.reset();
	return mActiveHandMotion.has_value();
}

/**
 * @details
 * - 有効な動きだけを、ゲーム時間で1フレームにつき一度進める。
 * - 使用時刻をまたいだら正確な使用ポーズの時刻にそろえ、LateUpdate の使用を予約する。
 */
void PlayerInventory::UpdateHandMotion()
{
	if (!ValidateHandMotion() || Time::GetDeltaTime() <= 0.0f) return;
	auto& active = *mActiveHandMotion;
	const auto frame = Time::GetFrameNumber();
	if (active.updateFrame == frame || active.usePending) return;
	active.updateFrame = frame;
	const float elapsed = active.elapsed + Time::GetDeltaTime();
	active.usePending = HandMotion::HasCrossedUseTime(active.definition, active.previousElapsed, elapsed);
	active.elapsed = elapsed;
	if (active.usePending) active.elapsed = HandMotion::GetUseElapsed(active.definition);
	active.previousElapsed = active.elapsed;
}

/**
 * @details
 * - 使用時刻に達しており、ゲーム時間が進んでいる場合だけ対象とカメラを取得する。
 * - 配置済みの瓶の位置と、使用キーの前方向をワールドへ変換して Use へ渡す。
 * - 使用結果を反映する前に再生状態を捨て、スロットから外した瓶へ同じ使用を繰り返さない。
 */
void PlayerInventory::UseHandMotionItem()
{
	if (!mActiveHandMotion || !mActiveHandMotion->usePending || Time::GetDeltaTime() <= 0.0f) return;
	auto* item = GetSelectedItem();
	auto* anchor = ResolveHoldAnchor();
	Vector3 position;
	Quaternion rotation;
	if (!item || !anchor || !HandMotion::TryEvaluate(mActiveHandMotion->definition, mActiveHandMotion->elapsed, position, rotation))
	{
		mActiveHandMotion.reset();
		return;
	}
	ItemUseContext context{};
	context.user = mOwner;
	context.useOrigin = item->GetOwner()->GetTransform()->GetWorldPosition();
	// キーの前方向をカメラの回転でワールドへ移す。瓶のモデルの軸や Grip の向きは投擲方向へ混ぜない。
	context.useDirection = Vector3::Transform(Vector3::UnitZ, rotation * anchor->GetWorldRotation());
	mActiveHandMotion.reset();
	const auto result = item->Use(context);
	if (result == ItemUseResult::Consumed) RemoveSelectedItem(true);
	else if (result == ItemUseResult::Released) RemoveSelectedItem(false);
}

void PlayerInventory::UpdateUnscaled()
{
	UpdateItemAim();
}

/**
 * @details
 * - 構え操作が押されているかを入力アクションから読み取る。
 * - 所持する瓶ごとに、選択中で有効な瓶だけを構え中にし、他の瓶の予測線を消す。
 */
void PlayerInventory::UpdateItemAim()
{
	const bool aiming = InputAction::Pressed(Action::AimItem);
	for (std::size_t index = 0; index < mSlots.size(); ++index)
	{
		if (auto* bottle = dynamic_cast<BottleItem*>(GetItemAt(index)))
			bottle->SetAiming(aiming && index == mSelectedSlot && bottle->IsEnabled() &&
				!bottle->GetOwner()->IsDestroyed() && bottle->GetOwner()->IsActive());
	}
}
