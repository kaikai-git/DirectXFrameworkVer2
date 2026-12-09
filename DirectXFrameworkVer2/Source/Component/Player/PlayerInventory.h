#pragma once

#include "Component.h"
#include "GameObject/GameObjectReference.h"
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

class ItemComponent;
class PlayerDetector;
class Transform;

/**
 * @brief アイテムの所持上限・スロット・選択・使用を管理する
 */
class PlayerInventory : public Component
{
	DECLARE_COMPONENT(PlayerInventory)

private:
	std::vector<GameObjectReference> mSlots;       //各スロットが参照するアイテムのゲームオブジェクト
	std::vector<std::string> mLoadedSlotUUIDs;    //全オブジェクトの読み込み完了後に解決するスロットUUID
	GameObjectReference mHoldAnchorReference;     //手持ちアイテムを追従させるカメラの参照
	std::size_t mSelectedSlot = 0;                //現在選択しているスロット番号
	int mCapacity = 6;                            //インベントリの最大スロット数
	std::string_view mHeldPoseWarning;            //同じ原因の警告を繰り返さないために保持するメッセージ

	//手持ち表示の親となるTransformを参照または自動探索する
	Transform* ResolveHoldAnchor();
	//ホイールと十字キーの入力から、選択スロットを動かす方向を求める
	int ReadSlotSelectionDirection() const;
	//指定したスロットが参照しているItemComponentを取得する
	ItemComponent* GetItemAt(std::size_t slotIndex) const;
	//参照先が存在しない最初の空きスロットを探す
	int FindFirstFreeSlot() const;
	//選択中だけ表示する状態を全所持アイテムへ反映する
	void ApplySelection();
	/** @return 手先に合わせる対象として選択中の持ち物。Grip の参照が未設定の場合は nullptr */
	ItemComponent* GetHeldItemWithGrip() const;
	/** @brief 選択中の持ち物に設定された手先の目標を、右腕の LimbIK に渡す */
	void UpdateHandRequests();
	/** @brief 右手の最終ポーズに合わせて選択中の持ち物を配置する */
	void PlaceHeldItems();
	//空きスロットを飛ばして次の所持アイテムへ切り替える
	void SelectNextOccupiedSlot(int direction);
	//選択アイテムの参照を外し、必要に応じてゲームオブジェクトも破棄する
	void RemoveSelectedItem(bool destroyItem);

public:
	PlayerInventory(GameObject* owner, int updateOrder = 15);

	void StartRuntime() override;
	void UpdateRuntime() override;
	void UpdateEditor(float deltaTime) override;
	void LateUpdateRuntime(float deltaTime) override;
	void LateUpdateEditor(float deltaTime) override;
	//空きスロットがあれば指定アイテムを取得する
	bool TryAddItem(ItemComponent* item);
	//指定したスロットを選択する
	bool SelectSlot(std::size_t slotIndex);
	//選択中のアイテム固有処理を実行する
	bool UseSelectedItem();

	ItemComponent* GetSelectedItem() const;
	std::size_t GetSelectedSlot() const { return mSelectedSlot; }
	int GetCapacity() const { return mCapacity; }
	int GetItemCount() const;
	bool IsFull() const { return GetItemCount() >= mCapacity; }

	void DebugComponent() override;
	void LoadComponent(const nlohmann::json& compJson) override;
	nlohmann::json SaveComponent() override;
};
