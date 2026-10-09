#pragma once

#include "Component.h"
#include "Component/Item/IItemUseTarget.h"
#include "GameObject/GameObjectReference.h"

/**
 * @brief 分針アイテムの取り付け状態、表示、取り付け時に続けて鳴る時計の演出音を管理する
 */
class GrandfatherClock : public Component, public IItemUseTarget
{
	DECLARE_COMPONENT(GrandfatherClock)

public:
	/**
	 * @brief 分針の参照、取り付け状態、演出音の回数と間隔を保存可能なPropertyとして登録する
	 * @param owner 時計のルートオブジェクト
	 * @param updateOrder Componentの更新順序
	 */
	GrandfatherClock(GameObject* owner, const int& updateOrder = 100);

	void StartRuntime() override;
	void UpdateRuntime(float deltaTime) override;
	void StartEditor() override;

	/**
	 * @brief 未装着の時計に分針が使われたときだけ取り付け、CallClockNum回の連続した演出音を開始する
	 * @param item 使用されたアイテム
	 * @param context アイテム使用時の情報
	 * @return 取り付けた場合はSucceeded、それ以外はFailed
	 */
	ItemUseResult OnItemUsed(ItemComponent& item, const ItemUseContext& context) override;

private:
	GameObjectReference mInstalledHandObject;
	bool mIsHandInstalled = false;
	int mCallClockNum = 5;				//取り付け時に時計が続けて鳴る回数
	float mChimeIntervalSeconds = 2.0f;	//続けて鳴らすときの1回ごとの間隔
	int mRemainingChimeCount = 0;		//今回の取り付けでまだ鳴らしていない回数（保存しない実行時の状態）
	float mElapsedSinceChime = 0.0f;	//直前に鳴らしてからの経過時間

	/** @brief 保存状態と針の表示がずれないよう、参照先の有効状態をそろえる */
	void SyncInstalledHandVisibility();
	/** @brief 1回目と2回目以降で同じ時計位置・音設定を使い、鳴らした分だけ残り回数を減らす */
	void EmitChime();
};
