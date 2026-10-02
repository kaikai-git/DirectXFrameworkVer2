#pragma once

#include "Component.h"
#include "Component/Item/IItemUseTarget.h"
#include "GameObject/GameObjectReference.h"

/**
 * @brief 分針アイテムの取り付け状態と時計側の表示を管理する
 */
class GrandfatherClock : public Component, public IItemUseTarget
{
	DECLARE_COMPONENT(GrandfatherClock)

public:
	/**
	 * @brief 分針の参照と取り付け状態を保存可能なPropertyとして登録する
	 * @param owner 時計のルートオブジェクト
	 * @param updateOrder Componentの更新順序
	 */
	GrandfatherClock(GameObject* owner, const int& updateOrder = 100);

	/** @brief Play開始時に保存された取り付け状態を針の表示へ反映する */
	void StartRuntime() override;
	/** @brief Edit開始時に保存された取り付け状態を針の表示へ反映する */
	void StartEditor() override;

	/**
	 * @brief 未装着の時計に分針が使われたときだけ取り付けて演出音を予約する
	 * @param item 使用されたアイテム
	 * @param context アイテム使用時の情報
	 * @return 取り付けた場合はSucceeded、それ以外はFailed
	 */
	ItemUseResult OnItemUsed(ItemComponent& item, const ItemUseContext& context) override;

private:
	GameObjectReference mInstalledHandObject;
	bool mIsHandInstalled = false;

	/** @brief 保存状態と針の表示がずれないよう、参照先の有効状態をそろえる */
	void SyncInstalledHandVisibility();
};
