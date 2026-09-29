#pragma once

#include "Component.h"
#include "GameObject/GameObjectReference.h"
#include <cstddef>
#include <string>
#include <vector>

class ItemComponent;
class PlayerDetector;
class Transform;

/**
 * @brief アイテムの所持上限・スロット・選択・使用・ドロップを管理する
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
	float mDropForwardDistance = 1.5f;            //プレイヤーから前方へ離して置く距離
	float mDropHeight = 0.2f;                     //プレイヤー位置からの配置高さ

	//手持ち表示の親となるTransformを参照または自動探索する
	Transform* ResolveHoldAnchor();
	//指定したスロットが参照しているItemComponentを取得する
	ItemComponent* GetItemAt(std::size_t slotIndex) const;
	//参照先が存在しない最初の空きスロットを探す
	int FindFirstFreeSlot() const;
	//選択中だけ表示する状態を全所持アイテムへ反映する
	void ApplySelection();
	//空きスロットを飛ばして次の所持アイテムへ切り替える
	void SelectNextOccupiedSlot(int direction);
	//選択アイテムの参照を外し、必要に応じてゲームオブジェクトも破棄する
	void RemoveSelectedItem(bool destroyItem);

public:
	PlayerInventory(GameObject* owner, const int& updateOrder = 15);

	void StartRuntime() override;
	void UpdateRuntime(float deltaTime) override;
	//空きスロットがあれば指定アイテムを取得する
	bool TryAddItem(ItemComponent* item);
	//指定したスロットを選択する
	bool SelectSlot(std::size_t slotIndex);
	//選択中のアイテム固有処理を実行する
	bool UseSelectedItem();
	//選択中のアイテムをワールドへ戻す
	bool DropSelectedItem();

	ItemComponent* GetSelectedItem() const;
	std::size_t GetSelectedSlot() const { return mSelectedSlot; }
	int GetCapacity() const { return mCapacity; }
	int GetItemCount() const;
	bool IsFull() const { return GetItemCount() >= mCapacity; }

	void DebugComponent() override;
	void LoadComponent(const nlohmann::json& compJson) override;
	nlohmann::json SaveComponent() override;
};
