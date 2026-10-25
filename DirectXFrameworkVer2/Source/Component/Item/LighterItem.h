#pragma once

#include "ItemComponent.h"
class LightComponent;

// 使用対象がなくても手元で点火と消火を切り替えられるライター
class LighterItem : public ItemComponent
{
	DECLARE_COMPONENT(LighterItem)

public:
	/**
	 * @brief ライターを工具として扱い、共通の取得・所持設定を使えるようにする
	 * @param owner 所有するGameObject
	 * @param updateOrder 更新順序
	 */
	LighterItem(GameObject* owner, const int& updateOrder = 20);

	/**
	 * @brief 使用対象に関係なく、子の炎ライトと対応する効果音を切り替える
	 * @param context 使用時の情報。点火と消火では対象を参照しない
	 * @return 炎ライトがあれば成功、見つからなければ失敗
	 */
	ItemUseResult Use(const ItemUseContext& context) override;
	/** @brief 炎表示用の子が増えても、従来と同じ最初の子ライトを探す @return 炎ライト。無ければnullptr */
	LightComponent* FindFlameLight() const;
	/** @brief 所持・表示状態に依存せず、炎ライトのEnableを点火状態として返す @return 点火中ならtrue */
	bool IsLit() const;

};
