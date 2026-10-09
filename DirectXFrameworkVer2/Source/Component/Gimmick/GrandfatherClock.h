#pragma once

#include "Component.h"
#include "Component/Item/IItemUseTarget.h"
#include "GameObject/GameObjectReference.h"

/**
 * @brief 分針アイテムの取り付け状態、表示、時計の定期的な演出音を管理する
 */
class GrandfatherClock : public Component, public IItemUseTarget
{
	DECLARE_COMPONENT(GrandfatherClock)

public:
	/**
	 * @brief 分針の参照、取り付け状態、演出音の間隔を保存可能なPropertyとして登録する
	 * @param owner 時計のルートオブジェクト
	 * @param updateOrder Componentの更新順序
	 */
	GrandfatherClock(GameObject* owner, const int& updateOrder = 100);

	/** @brief Play開始時に保存された取り付け状態を針の表示へ反映する */
	void StartRuntime() override;
	/** @brief 取り付け後の演出音を、Play中の経過時間に応じて予約する */
	void UpdateRuntime(float deltaTime) override;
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
	int mCallClockNum = 5;				//時計がなる回数
	int currentCallNUm = 0;				//現在の時計がなった回数
	float mElapsedSinceChime = 0.0f;

	/** @brief 保存状態と針の表示がずれないよう、参照先の有効状態をそろえる */
	void SyncInstalledHandVisibility();
	/** @brief 取付時と定期再生で同じ時計位置・音設定を使用する */
	void EmitChime();
};
